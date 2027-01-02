// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"archive/zip"
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
)

type fixture map[string][]byte

func (f fixture) RoundTrip(req *http.Request) (*http.Response, error) {
	data, ok := f[req.URL.String()]
	if !ok {
		return nil, fmt.Errorf("unexpected request %s", req.URL)
	}
	return &http.Response{StatusCode: 200, Body: io.NopCloser(bytes.NewReader(data))}, nil
}
func mock(t *testing.T, v string, payload []byte) fixture {
	a := asset{base(v), fmt.Sprintf("sha256:%x", sha256.Sum256(payload)), int64(len(payload))}
	data, _ := json.Marshal(release{Tag: "v" + v, Assets: []asset{a}})
	f := fixture{latest: data, "https://github.com/" + repo + "/releases/download/v" + v + "/" + a.Name: payload}
	before := client.Transport
	client.Transport = f
	t.Cleanup(func() { client.Transport = before })
	return f
}
func put(t *testing.T, path, data string) {
	t.Helper()
	if err := os.MkdirAll(filepath.Dir(path), 0755); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(path, []byte(data), 0644); err != nil {
		t.Fatal(err)
	}
}
func expect(t *testing.T, path, data string) {
	t.Helper()
	b, err := os.ReadFile(path)
	if err != nil || string(b) != data {
		t.Fatalf("unexpected contents of %s: %q, %v", path, b, err)
	}
}
func TestRelease(t *testing.T) {
	for _, v := range []string{"1.10.0", "2.0.0", "1.9.12"} {
		if !newer(v, "1.9.2") {
			t.Error(v)
		}
	}
	for _, v := range []string{"1.9.2", "1.09.3", "1.0.0", "2.0.0-beta.1", "1.9.9999999", "../../x"} {
		if newer(v, "1.9.2") {
			t.Error(v)
		}
	}
	f := mock(t, "1.10.0", []byte("payload"))
	ctx := context.Background()
	v, a, err := game(ctx, "1.9.2")
	if v != "1.10.0" || err != nil {
		t.Fatal(v, err)
	}
	a.Digest = "sha256:" + strings.Repeat("0", 64)
	if download(ctx, v, a, filepath.Join(t.TempDir(), "bad")) == nil {
		t.Fatal("accepted damaged download")
	}
	f[latest] = bytes.Replace(f[latest], []byte("sha256:"), []byte("unknown:"), 1)
	if _, _, err := game(ctx, "1.9.2"); err == nil {
		t.Fatal("accepted missing digest")
	}
}
func TestZipPaths(t *testing.T) {
	for _, name := range []string{"../prince", "runtime/../../prince", "runtime\\escape", "C:/prince", "/prince"} {
		dir := t.TempDir()
		path := filepath.Join(dir, "test.zip")
		file, err := os.Create(path)
		if err != nil {
			t.Fatal(err)
		}
		z := zip.NewWriter(file)
		z.Create("test/" + name)
		z.Close()
		file.Close()
		s := stage{dir: filepath.Join(dir, "new")}
		if s.unpack(path, "test.zip") == nil {
			t.Errorf("accepted %s", name)
		}
	}
}
func TestRollback(t *testing.T) {
	t.Chdir(t.TempDir())
	put(t, launcher, "old")
	put(t, engine, "old")
	put(t, "temp/new/"+engine, "updated")
	put(t, "temp/new/doc/new", "extra")
	root, err := os.OpenRoot(".")
	if err != nil {
		t.Fatal(err)
	}
	defer root.Close()
	s := stage{paths: []string{engine, "doc/new", launcher}}
	if err = s.apply(root, "temp"); err == nil || err == recovery {
		t.Fatal(err)
	}
	expect(t, launcher, "old")
	expect(t, engine, "old")
	if _, err = os.Stat("doc/new"); !os.IsNotExist(err) {
		t.Fatal("rollback left new file")
	}
}
func TestLinuxArchive(t *testing.T) {
	path := os.Getenv("PPR_TEST_ARCHIVE")
	if path == "" || runtime.GOOS != "linux" {
		t.Skip("set PPR_TEST_ARCHIVE to a local Linux tar.gz")
	}
	payload, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	v := strings.TrimSuffix(strings.TrimPrefix(filepath.Base(path), "prince-of-persia-remastered-v"), "-"+platform)
	mock(t, v, payload)
	t.Chdir(t.TempDir())
	put(t, marker, "1.0.0")
	put(t, launcher, "previous")
	personal := []string{"data/res_sands_time.pak", "data/res_snes.pak.disabled", "PPR-SLOT-1.SAV", "SDLPoP.ini", "data/pack-manager.cfg", "mods/my-mod/settings.txt", "replays/demo.p1r"}
	for _, p := range personal {
		put(t, p, "mine")
	}
	for _, ok := range []bool{false, true} {
		ch := make(chan bool, 1)
		ch <- ok
		err = install(context.Background(), v, ch)
		if ok {
			if err != nil {
				t.Fatal(err)
			}
			expect(t, marker, v+"\n")
		} else {
			if err == nil || err.Error() != "cancelled" {
				t.Fatal(err)
			}
			expect(t, launcher, "previous")
		}
		for _, p := range personal {
			expect(t, p, "mine")
		}
		files, _ := filepath.Glob(".ppr-update*")
		if len(files) != 0 {
			t.Error(files)
		}
	}
}

func TestPackDiscovery(t *testing.T) {
	t.Chdir(t.TempDir())
	put(t, "data/res_sands_time.pak", "previous")
	put(t, "data/res_mac_native_full.pak", "custom")
	put(t, "data/res_snes.pak.disabled", "previous")
	old := fmt.Sprintf("%x", sha256.Sum256([]byte("previous")))
	var entries map[string]pack
	if err := json.Unmarshal(included, &entries); err != nil {
		t.Fatal(err)
	}
	next := entries["sands_time"]
	next.Previous = []string{old, next.Output}
	next.Output = strings.Repeat("b", 64)
	next.Patch = strings.Repeat("a", 64)
	entries["sands_time"] = next
	f := mock(t, "2.0.0", []byte("ok"))
	f[catalog], _ = json.Marshal(entries)
	read, write, err := os.Pipe()
	if err != nil {
		t.Fatal(err)
	}
	prev := os.Stdout
	os.Stdout = write
	ok := packs(context.Background())
	os.Stdout = prev
	write.Close()
	data, err := io.ReadAll(read)
	read.Close()
	records := string(data)
	if err != nil || !ok || !strings.Contains(records, next.Patch+" "+next.Output+" "+old+"\n") ||
		strings.Contains(records, "mac_native_full") || strings.Count(records, old) != 1 {
		t.Fatal(ok, err, records)
	}
}

func TestWindowsArchive(t *testing.T) {
	path := os.Getenv("PPR_TEST_ZIP")
	if path == "" {
		t.Skip("set PPR_TEST_ZIP to a local Windows release")
	}
	dir := t.TempDir()
	s := stage{dir: dir}
	if err := s.unpack(path, filepath.Base(path)); err != nil {
		t.Fatal(err)
	}
	for _, name := range []string{"SDL2.dll", "data/res_dos.pak", marker} {
		if _, err := os.Stat(filepath.Join(dir, name)); err != nil {
			t.Fatal(err)
		}
	}
	if _, err := os.Stat(filepath.Join(dir, "SDLPoP.ini")); !os.IsNotExist(err) {
		t.Fatal("attempted to copy settings")
	}
}
