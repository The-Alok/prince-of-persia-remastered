// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"archive/tar"
	"archive/zip"
	"compress/gzip"
	"context"
	"crypto/sha256"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"slices"
	"strings"
	"time"
)

var exeSuffix = map[string]string{"windows": ".exe"}[runtime.GOOS]
var launcher = "prince" + exeSuffix
var updater = "runtime/prince-update" + exeSuffix
var engine = "runtime/prince-engine" + exeSuffix

const marker = "runtime/version.txt"

func download(ctx context.Context, v string, a asset, path string) error {
	body, err := get(ctx, "https://github.com/"+repo+"/releases/download/v"+v+"/"+a.Name)
	if err != nil {
		return err
	}
	defer body.Close()
	f, err := os.OpenFile(path, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0600)
	if err != nil {
		return err
	}
	defer f.Close()
	hash := sha256.New()
	out := io.MultiWriter(f, hash)
	var total, last int64
	for total <= a.Size {
		n, err := io.CopyN(out, body, min(128<<10, a.Size+1-total))
		total += n
		pct := total * 90 / a.Size
		if pct > last {
			fmt.Println("progress", pct)
			last = pct
		}
		if err == io.EOF {
			break
		}
		if err != nil {
			return err
		}
	}
	if total != a.Size || fmt.Sprintf("sha256:%x", hash.Sum(nil)) != a.Digest {
		return errors.New("release verification failed")
	}
	return f.Close()
}

// Only publisher-owned files are updated. Never import an archive's user
// settings, optional PAKs, saves, mods, replay files or links.
func managed(name string) bool {
	switch name {
	case launcher, engine, updater, marker, "data/res_dos.pak", "data/music/names.txt", "launch.sh", "launch.bat", "BUILD_INFO.json", "BUILD_INFO_WINDOWS.json", "README.md", "README.upstream.md", "CREDITS.md", "COPYING", "SHA256SUMS":
		return true
	}
	if strings.HasPrefix(name, "data/") {
		return slices.Contains([]string{".bin", ".pal", ".png", ".wav", ".DAT"}, filepath.Ext(name))
	}
	return strings.HasPrefix(name, "doc/") || strings.HasPrefix(name, "licenses/") ||
		strings.HasPrefix(name, "runtime/lib/") || strings.HasPrefix(name, "Frameworks/") ||
		(!strings.Contains(name, "/") && strings.HasSuffix(strings.ToLower(name), ".dll"))
}

type stage struct {
	dir   string
	paths []string
	bytes int64
}

func (s *stage) add(name string, r io.Reader, size int64) error {
	if !fs.ValidPath(name) || strings.ContainsAny(name, "\\:") || !filepath.IsLocal(name) || size < 0 || size > maxGame || s.bytes+size > 512<<20 || len(s.paths) >= 8192 {
		return errors.New("invalid archive entry")
	}
	s.bytes += size
	if !managed(name) {
		return nil
	}
	path := filepath.Join(s.dir, name)
	if err := os.MkdirAll(filepath.Dir(path), 0755); err != nil {
		return err
	}
	mode := fs.FileMode(0644)
	if name == launcher || name == engine || name == updater || name == "launch.sh" {
		mode = 0755
	}
	f, err := os.OpenFile(path, os.O_CREATE|os.O_WRONLY|os.O_EXCL, mode)
	if err != nil {
		return err
	}
	n, err := io.Copy(f, io.LimitReader(r, size+1))
	closeErr := f.Close()
	if err != nil || n != size {
		return errors.New("incomplete entry")
	}
	s.paths = append(s.paths, name)
	return closeErr
}

func (s *stage) unpack(path, filename string) error {
	if strings.HasSuffix(filename, ".dmg") {
		return s.mount(path)
	}
	if strings.HasSuffix(filename, ".zip") {
		z, err := zip.OpenReader(path)
		if err != nil {
			return err
		}
		defer z.Close()
		prefix := strings.TrimSuffix(filename, ".zip") + "/"
		for _, item := range z.File {
			if !item.Mode().IsRegular() || !strings.HasPrefix(item.Name, prefix) {
				return errors.New("invalid zip entry")
			}
			src, err := item.Open()
			if err != nil {
				return err
			}
			err = s.add(strings.TrimPrefix(item.Name, prefix), src, int64(item.UncompressedSize64))
			src.Close()
			if err != nil {
				return err
			}
		}
		return nil
	}
	f, err := os.Open(path)
	if err != nil {
		return err
	}
	defer f.Close()
	gz, err := gzip.NewReader(f)
	if err != nil {
		return err
	}
	defer gz.Close()
	tr := tar.NewReader(gz)
	prefix := strings.TrimSuffix(filename, ".tar.gz") + "/"
	for {
		h, err := tr.Next()
		if err == io.EOF {
			return nil
		}
		if err != nil {
			return err
		}
		if h.Typeflag != tar.TypeReg || !strings.HasPrefix(h.Name, prefix) {
			return errors.New("invalid tar entry")
		}
		if err = s.add(strings.TrimPrefix(h.Name, prefix), tr, h.Size); err != nil {
			return err
		}
	}
}

// Match the macOS bootstrap's per-user game directory. The .app and the
// existing runtime/Frameworks link stay in place.
func (s *stage) mount(path string) error {
	mount := filepath.Join(filepath.Dir(s.dir), "volume")
	if err := os.Mkdir(mount, 0700); err != nil {
		return err
	}
	if err := exec.Command("/usr/bin/hdiutil", "attach", "-readonly", "-nobrowse", "-mountpoint", mount, path).Run(); err != nil {
		return err
	}
	defer exec.Command("/usr/bin/hdiutil", "detach", mount).Run()
	app := filepath.Join(mount, "Prince of Persia Remastered.app")
	if err := exec.Command("/usr/bin/codesign", "--verify", "--deep", app).Run(); err != nil {
		return err
	}
	root := filepath.Join(app, "Contents/Resources/game")
	if err := filepath.WalkDir(root, func(path string, d fs.DirEntry, err error) error {
		if err != nil || d.IsDir() {
			return err
		}
		name, err := filepath.Rel(root, path)
		if err != nil {
			return err
		}
		if name == "runtime/Frameworks" {
			return nil
		}
		if !d.Type().IsRegular() {
			return errors.New("unexpected link in app")
		}
		info, err := d.Info()
		if err != nil {
			return err
		}
		f, err := os.Open(path)
		if err != nil {
			return err
		}
		defer f.Close()
		return s.add(name, f, info.Size())
	}); err != nil {
		return err
	}
	return os.Symlink("../Frameworks", filepath.Join(s.dir, "runtime/Frameworks"))
}

func (s *stage) validate(ctx context.Context, v string) error {
	for _, path := range []string{engine, launcher, updater, marker, "data/res_dos.pak"} {
		if !slices.Contains(s.paths, path) {
			return errors.New("incomplete release")
		}
	}
	data, err := os.ReadFile(filepath.Join(s.dir, marker))
	if err != nil || strings.TrimSpace(string(data)) != v {
		return errors.New("version mismatch")
	}
	cmd := exec.CommandContext(ctx, filepath.Join(s.dir, launcher), "--version")
	cmd.Dir = s.dir
	cmd.Env = append(os.Environ(), "SDL_VIDEODRIVER=dummy", "SDL_AUDIODRIVER=dummy")
	out, err := cmd.Output()
	if err != nil || !strings.Contains(string(out), "Remastered v"+v) {
		return errors.New("new game failed startup test")
	}
	return nil
}

var recovery = errors.New("rollback incomplete, previous files retained in update folder")

// Stage and backup live on the destination filesystem. Replace the launcher
// last and restore files in reverse order on any rename or permission error.
func (s *stage) apply(root *os.Root, work string) (err error) {
	type change struct{ name, backup string }
	var changes []change
	defer func() {
		if err == nil {
			return
		}
		for _, c := range slices.Backward(changes) {
			if c.backup != "" {
				if root.Rename(c.backup, c.name) != nil {
					err = recovery
				}
			} else if e := root.Remove(c.name); e != nil && !os.IsNotExist(e) {
				err = recovery
			}
		}
	}()
	order := slices.DeleteFunc(slices.Clone(s.paths), func(n string) bool { return n == launcher })
	for _, name := range append(order, launcher) {
		dest := filepath.FromSlash(name)
		if err = root.MkdirAll(filepath.Dir(dest), 0755); err != nil {
			return err
		}
		for dir := filepath.Dir(dest); dir != "."; dir = filepath.Dir(dir) {
			info, e := root.Lstat(dir)
			if e != nil || !info.IsDir() {
				return errors.New("unexpected destination link")
			}
		}
		backup := ""
		if info, e := root.Lstat(dest); e == nil {
			if !info.Mode().IsRegular() {
				return errors.New("unexpected destination file")
			}
			backup = filepath.Join(work, "old", dest)
			if err = root.MkdirAll(filepath.Dir(backup), 0700); err != nil {
				return err
			}
			if err = root.Rename(dest, backup); err != nil {
				return err
			}
		} else if !os.IsNotExist(e) {
			return e
		}
		changes = append(changes, change{dest, backup})
		if err = root.Rename(filepath.Join(work, "new", dest), dest); err != nil {
			return err
		}
	}
	return nil
}

func install(ctx context.Context, requested string, permit <-chan bool) (err error) {
	data, err := os.ReadFile(marker)
	if err != nil {
		return err
	}
	current := strings.TrimSpace(string(data))
	if !newer(requested, current) {
		return errors.New("not a newer release")
	}
	if _, err = os.Stat(".git"); !os.IsNotExist(err) {
		return errors.New("source checkout")
	}
	v, a, err := game(ctx, current)
	if err != nil || v != requested {
		return errors.New("release changed, check again")
	}
	root, err := os.OpenRoot(".")
	if err != nil {
		return err
	}
	defer root.Close()
	work, err := os.MkdirTemp(".", ".ppr-update-")
	if err != nil {
		return err
	}
	defer func() {
		if err != recovery {
			os.RemoveAll(work)
		}
	}()
	dir, err := filepath.Abs(work)
	if err != nil {
		return err
	}
	path := filepath.Join(dir, a.Name)
	if err = download(ctx, v, a, path); err != nil {
		return err
	}
	fmt.Println("progress 92")
	s := stage{dir: filepath.Join(dir, "new")}
	if err = s.unpack(path, a.Name); err != nil {
		return err
	}
	if err = s.validate(ctx, v); err != nil {
		return err
	}
	fmt.Println("ready")
	select {
	case ok := <-permit:
		if !ok {
			return errors.New("cancelled")
		}
	case <-ctx.Done():
		return ctx.Err()
	}
	// The Windows launcher must release its EXE and DLLs. This helper is
	// running from a temporary copy outside the set of installed files.
	if runtime.GOOS == "windows" {
		defer func() {
			if err != nil {
				os.WriteFile("runtime/update-error.txt", []byte("Update failed. Check permissions and free space."), 0600)
			}
			exec.Command("./"+launcher, "--updates").Start()
		}()
		for i := 0; i < 100; i++ {
			f, e := os.OpenFile(launcher, os.O_WRONLY, 0)
			if e == nil {
				f.Close()
				break
			}
			time.Sleep(100 * time.Millisecond)
		}
	}
	lock, err := root.OpenFile(".ppr-update.lock", os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
	if err != nil {
		return err
	}
	lock.Close()
	defer root.Remove(".ppr-update.lock")
	if now, e := root.ReadFile(marker); e != nil || string(now) != string(data) {
		return errors.New("installation changed")
	}
	return s.apply(root, work)
}
