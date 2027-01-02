// SPDX-License-Identifier: GPL-3.0-or-later
// The launcher owns the UI. This non-interactive child only accepts fixed
// operations and reports bounded ASCII records over a private stdout pipe.
package main

import (
	"context"
	"crypto/sha256"
	_ "embed"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"runtime"
	"slices"
	"strconv"
	"strings"
	"time"
)

const repo = "The-Alok/prince-of-persia-remastered"
const latest = "https://api.github.com/repos/" + repo + "/releases/latest"
const catalog = "https://raw.githubusercontent.com/" + repo + "/master/tools/updater/packs.json"
const packHost = "https://prince-remastered-packs.pages.dev/"
const maxPack = 64 << 20
const maxGame = 128 << 20

//go:embed packs.json
var included []byte

var digest = regexp.MustCompile(`^[0-9a-f]{64}$`)
var version = regexp.MustCompile(`^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})$`)
var client = &http.Client{CheckRedirect: func(req *http.Request, via []*http.Request) error {
	if len(via) > 5 || req.URL.Scheme != "https" || (req.URL.Host != "release-assets.githubusercontent.com" && req.URL.Host != "objects.githubusercontent.com") {
		return errors.New("unexpected redirect")
	}
	return nil
}}

func newer(v, current string) bool {
	if !version.MatchString(v) || !version.MatchString(current) {
		return false
	}
	b := strings.Split(current, ".")
	for i, n := range strings.Split(v, ".") {
		x, _ := strconv.Atoi(n)
		y, _ := strconv.Atoi(b[i])
		if x != y {
			return x > y
		}
	}
	return false
}

func get(ctx context.Context, url string) (io.ReadCloser, error) {
	req, err := http.NewRequestWithContext(ctx, "GET", url, nil)
	if err != nil {
		return nil, err
	}
	req.Header.Set("User-Agent", "PrinceRemastered-Launcher")
	resp, err := client.Do(req)
	if err != nil {
		return nil, err
	}
	if resp.StatusCode != http.StatusOK {
		resp.Body.Close()
		return nil, errors.New(resp.Status)
	}
	return resp.Body, nil
}

func metadata(ctx context.Context, url string, target any) error {
	body, err := get(ctx, url)
	if err != nil {
		return err
	}
	defer body.Close()
	data, err := io.ReadAll(io.LimitReader(body, 1<<20))
	if err != nil || len(data) >= 1<<20 {
		return errors.New("invalid metadata size")
	}
	return json.Unmarshal(data, target)
}

type asset struct {
	Name, Digest string
	Size         int64
}
type release struct {
	Tag               string `json:"tag_name"`
	Draft, Prerelease bool
	Assets            []asset
}

var platform = map[string]string{"linux": "linux-x86_64.tar.gz", "windows": "windows-x86_64.zip", "darwin": "macos-arm64.dmg"}[runtime.GOOS]

func base(v string) string { return "prince-of-persia-remastered-v" + v + "-" + platform }

func game(ctx context.Context, current string) (string, asset, error) {
	var r release
	if err := metadata(ctx, latest, &r); err != nil {
		return "", asset{}, err
	}
	v := strings.TrimPrefix(r.Tag, "v")
	if r.Draft || r.Prerelease || r.Tag != "v"+v || !version.MatchString(v) {
		return "", asset{}, errors.New("invalid release")
	}
	if !newer(v, current) {
		return "", asset{}, nil
	}
	for _, a := range r.Assets {
		if a.Name == base(v) && a.Size > 0 && a.Size <= maxGame && strings.HasPrefix(a.Digest, "sha256:") && digest.MatchString(a.Digest[7:]) {
			return v, a, nil
		}
	}
	return "", asset{}, errors.New("missing verified build")
}

type pack struct {
	Previous         []string
	Size, OutputSize int
	Patch, Output    string
}

func (p pack) valid() bool {
	return digest.MatchString(p.Patch) && digest.MatchString(p.Output) && p.Size >= 16 && p.Size <= maxPack && p.OutputSize >= 16 && p.OutputSize <= maxPack
}

func installed(id string) string {
	path := "data/res_" + id + ".pak"
	info, err := os.Lstat(path)
	if os.IsNotExist(err) {
		return "-"
	}
	if err != nil || !info.Mode().IsRegular() || info.Size() > maxPack {
		return "custom"
	}
	f, err := os.Open(path)
	if err != nil {
		return "custom"
	}
	defer f.Close()
	h := sha256.New()
	if _, err = io.Copy(h, io.LimitReader(f, maxPack+1)); err != nil {
		return "custom"
	}
	return fmt.Sprintf("%x", h.Sum(nil))
}

func packs(ctx context.Context) bool {
	var embedded, remote map[string]pack
	if json.Unmarshal(included, &embedded) != nil {
		return false
	}
	ok := metadata(ctx, catalog, &remote) == nil
	for id, p := range embedded {
		// Never go backwards if a cached feed predates this launcher.
		if r := remote[id]; ok && r.valid() && slices.Contains(r.Previous, p.Output) && r.Output != p.Output {
			r.Previous = append(r.Previous, p.Previous...)
			p = r
		} else if !r.valid() {
			ok = false
		}
		old := installed(id)
		if old == "-" || (digest.MatchString(old) && old != p.Output && slices.Contains(p.Previous, old)) {
			fmt.Printf("pack %s %d %d %s %s %s\n", id, p.Size, p.OutputSize, p.Patch, p.Output, old)
		}
	}
	return ok
}

func run() error {
	if len(os.Args) != 3 {
		return errors.New("usage: prince-update check VERSION | install VERSION | fetch PATH")
	}
	op, arg := os.Args[1], os.Args[2]
	ctx, cancel := context.WithTimeout(context.Background(), 2*time.Minute)
	defer cancel()
	if op == "fetch" {
		if !regexp.MustCompile(`^[0-9a-f]{12}/[a-z0-9-]+\.ppr$`).MatchString(arg) {
			return errors.New("invalid pack path")
		}
		body, err := get(ctx, packHost+arg)
		if err != nil {
			return err
		}
		defer body.Close()
		_, err = io.Copy(os.Stdout, io.LimitReader(body, maxPack+1))
		return err
	}
	exe, err := os.Executable()
	if err != nil {
		return err
	}
	if err = os.Chdir(filepath.Dir(filepath.Dir(exe))); err != nil {
		return err
	}
	if !version.MatchString(arg) {
		return errors.New("invalid version")
	}
	// EOF cancels outstanding HTTP work if the launcher leaves early.
	permit := make(chan bool, 1)
	go func() {
		var token [1]byte
		_, err := io.ReadFull(os.Stdin, token[:])
		if err != nil || token[0] != 'Y' {
			cancel()
			permit <- false
			return
		}
		permit <- true
	}()
	switch op {
	case "check":
		quick, stop := context.WithTimeout(ctx, 9*time.Second)
		defer stop()
		status := make(chan bool, 1)
		go func() { status <- packs(quick) }()
		v, a, err := game(quick, arg)
		if v != "" {
			fmt.Printf("game %s %d\n", v, a.Size)
		}
		fmt.Printf("checked %t %t\n", err == nil, <-status)
		return nil
	case "install":
		return install(ctx, arg, permit)
	}
	return errors.New("invalid operation")
}
func main() {
	if err := run(); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}
