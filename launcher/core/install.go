package core

import (
	"archive/zip"
	"bytes"
	"crypto/sha256"
	_ "embed"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"time"
)

//go:embed vicehook.txt
var officialList string

// Erreurs que la fenetre sait expliquer.
var (
	ErrNetwork  = errors.New("reseau")
	ErrChecksum = errors.New("empreinte")
	ErrLocked   = errors.New("verrou")
	ErrDenied   = errors.New("acces")
	ErrOff      = errors.New("desactive")
	ErrManual   = errors.New("manuel")
)

type Installer struct {
	BundleURL, ReleaseURL string
	Client                *http.Client
	Cache                 string // dossier de travail du launcher
	Asi                   []byte // Obsidian livre avec le launcher
	Version               string
	Banner                []byte
	Progress              func(step string, done, total int64)
}

// Transport : nil, celui de Go avec les certificats de Windows. Seuls les essais en mettent un autre.
var Transport http.RoundTripper

func NewInstaller(cache string) *Installer {
	return &Installer{
		BundleURL:  "https://github.com/0x000NULL/vicehook/releases/latest/download/vicehook-bundle.json",
		ReleaseURL: "https://api.github.com/repos/PiToOTer/Obsidian/releases/latest",
		Client:     &http.Client{Timeout: 10 * time.Minute, Transport: Transport}, Cache: cache, Progress: func(string, int64, int64) {},
	}
}

type Result struct {
	ViceHook                                 string // version, "" si inconnue
	HookForeign                              bool   // ViceHook.dll d'un autre projet, laisse en place
	Obsidian                                 string
	HookChanged, ObsidianChanged, OldRemoved bool
}

func sum(b []byte) string { h := sha256.Sum256(b); return hex.EncodeToString(h[:]) }

func official() map[string]string {
	m := map[string]string{}
	for _, l := range strings.Split(officialList, "\n") {
		if f := strings.Fields(l); len(f) == 2 {
			m[f[0]] = f[1]
		}
	}
	return m
}

// Newer : a est une version plus recente que b.
func Newer(a, b string) bool {
	x, y := strings.Split(strings.TrimPrefix(a, "v"), "."), strings.Split(strings.TrimPrefix(b, "v"), ".")
	for i := 0; i < 3; i++ {
		n, m := 0, 0
		if i < len(x) {
			n, _ = strconv.Atoi(x[i])
		}
		if i < len(y) {
			m, _ = strconv.Atoi(y[i])
		}
		if n != m {
			return n > m
		}
	}
	return false
}

func (in *Installer) get(url, step string, max int64) ([]byte, error) {
	req, err := http.NewRequest("GET", url, nil)
	if err != nil {
		return nil, ErrNetwork
	}
	req.Header.Set("User-Agent", "ObsidianLauncher")
	r, err := in.Client.Do(req)
	if err != nil {
		return nil, fmt.Errorf("%w: %v", ErrNetwork, err)
	}
	defer r.Body.Close()
	if r.StatusCode != 200 {
		return nil, fmt.Errorf("%w: HTTP %d", ErrNetwork, r.StatusCode)
	}
	var b bytes.Buffer
	part := make([]byte, 64<<10)
	for {
		n, e := r.Body.Read(part)
		b.Write(part[:n])
		if int64(b.Len()) > max {
			return nil, ErrChecksum
		}
		if step != "" {
			in.Progress(step, int64(b.Len()), r.ContentLength)
		}
		if e == io.EOF {
			return b.Bytes(), nil
		}
		if e != nil {
			return nil, fmt.Errorf("%w: %v", ErrNetwork, e)
		}
	}
}

func explain(e error) error {
	if e == nil {
		return nil
	}
	if errors.Is(e, os.ErrPermission) {
		return fmt.Errorf("%w: %v", ErrDenied, e)
	}
	if isLocked(e) {
		return fmt.Errorf("%w: %v", ErrLocked, e)
	}
	return e
}

// Ecrit a cote puis renomme : le fichier du joueur n'est jamais a moitie ecrit.
func write(path string, b []byte) error {
	tmp := path + ".obsidian-tmp"
	if e := os.WriteFile(tmp, b, 0o644); e != nil {
		os.Remove(tmp)
		return explain(e)
	}
	if e := os.Rename(tmp, path); e != nil {
		os.Remove(tmp)
		if os.IsPermission(e) && isFile(path) { // Windows repond "acces refuse" quand le jeu tient le fichier
			return fmt.Errorf("%w: %v", ErrLocked, e)
		}
		return explain(e)
	}
	return nil
}

func disabled(path string) bool { return isFile(path+".off") || isFile(path+".disabled") }

type bundle struct {
	Schema  int
	Version string
	Zip     struct {
		URL, Sha256 string
		Size        int64
	}
	Files []struct{ Path, Sha256 string }
}

var githubURL = regexp.MustCompile(`^https://github\.com/0x000NULL/vicehook/releases/download/`)

// ViceHook : absent, il est telecharge ; une version officielle plus ancienne est remplacee, une copie gardee ;
// celui d'un autre projet ou une version plus recente reste tel quel.
func (in *Installer) viceHook(mods string, r *Result) error {
	path := filepath.Join(mods, "ViceHook.dll")
	old, readErr := os.ReadFile(path)
	have := ""
	if readErr == nil {
		have = official()[sum(old)]
	} else if !os.IsNotExist(readErr) {
		return explain(readErr)
	} else if disabled(path) {
		return ErrOff
	}
	raw, err := in.get(in.BundleURL, "", 1<<20)
	var b bundle
	if err == nil && (json.Unmarshal(raw, &b) != nil || b.Schema != 1) {
		err = ErrNetwork
	}
	if err != nil {
		if readErr == nil { // hors ligne, mais deja installe
			r.ViceHook, r.HookForeign = have, have == ""
			return nil
		}
		return err
	}
	want := ""
	for _, f := range b.Files {
		if f.Path == "bin/ViceHook.dll" {
			want = strings.ToLower(f.Sha256)
		}
	}
	if readErr == nil {
		if sum(old) == want {
			r.ViceHook = b.Version
			return nil
		}
		if have == "" {
			r.HookForeign = true
			return nil
		}
		if !Newer(b.Version, have) {
			r.ViceHook = have
			return nil
		}
	}
	if want == "" || (in.BundleURL[:18] == "https://github.com" && !githubURL.MatchString(b.Zip.URL)) {
		return ErrChecksum
	}
	z, err := in.get(b.Zip.URL, "vicehook", 200<<20)
	if err != nil {
		if readErr == nil {
			r.ViceHook = have
			return nil
		}
		return err
	}
	if sum(z) != strings.ToLower(b.Zip.Sha256) {
		return ErrChecksum
	}
	dll, err := unzip(z, "bin/ViceHook.dll")
	if err != nil || sum(dll) != want {
		return ErrChecksum
	}
	if readErr == nil {
		back := filepath.Join(filepath.Dir(mods), "ViceHook-backup")
		if e := os.MkdirAll(back, 0o755); e != nil {
			return explain(e)
		}
		if e := write(filepath.Join(back, "ViceHook-"+have+".dll"), old); e != nil {
			return e
		}
	}
	if e := write(path, dll); e != nil {
		return e
	}
	// La licence MIT et les credits accompagnent chaque copie.
	for _, f := range []string{"LICENSE", "NOTICE.md"} {
		if t, e := unzip(z, f); e == nil && !isFile(filepath.Join(mods, "ViceHook-"+f)) {
			write(filepath.Join(mods, "ViceHook-"+f), t)
		}
	}
	r.ViceHook, r.HookChanged = b.Version, true
	return nil
}

func unzip(z []byte, name string) ([]byte, error) {
	a, e := zip.NewReader(bytes.NewReader(z), int64(len(z)))
	if e != nil {
		return nil, e
	}
	for _, f := range a.File {
		n := strings.ReplaceAll(f.Name, "\\", "/")
		if n == name || strings.HasSuffix(n, "/"+name) && strings.Count(n, "/") == strings.Count(name, "/")+1 {
			if f.UncompressedSize64 > 100<<20 {
				return nil, ErrChecksum
			}
			r, e := f.Open()
			if e != nil {
				return nil, e
			}
			defer r.Close()
			return io.ReadAll(io.LimitReader(r, 100<<20))
		}
	}
	return nil, os.ErrNotExist
}

// La version la plus recente d'Obsidian : celle de GitHub si elle depasse celle du launcher.
func (in *Installer) newest() ([]byte, string) {
	raw, err := in.get(in.ReleaseURL, "", 4<<20)
	if err != nil {
		return in.Asi, in.Version
	}
	var rel struct {
		TagName string `json:"tag_name"`
		Assets  []struct {
			Name, Digest string
			URL          string `json:"browser_download_url"`
		}
	}
	if json.Unmarshal(raw, &rel) != nil || !Newer(rel.TagName, in.Version) {
		return in.Asi, in.Version
	}
	v := strings.TrimPrefix(rel.TagName, "v")
	for _, a := range rel.Assets {
		if !strings.EqualFold(a.Name, "Obsidian-"+v+".zip") || !strings.HasPrefix(a.Digest, "sha256:") {
			continue
		}
		file := filepath.Join(in.Cache, a.Name)
		z, e := os.ReadFile(file)
		if e != nil || "sha256:"+sum(z) != a.Digest {
			if z, e = in.get(a.URL, "obsidian", 100<<20); e != nil || "sha256:"+sum(z) != a.Digest {
				break
			}
			os.MkdirAll(in.Cache, 0o755)
			write(file, z)
		}
		if asi, e := unzip(z, "Obsidian.asi"); e == nil {
			return asi, v
		}
	}
	return in.Asi, in.Version
}

// Install met ViceHook et Obsidian dans le dossier mods du port. Les reglages et les voitures du joueur ne sont pas touches.
func (in *Installer) Install(p Port) (r Result, err error) {
	if p.Bad || p.Mods == "" {
		return r, ErrManual
	}
	if e := os.MkdirAll(p.Mods, 0o755); e != nil {
		return r, explain(e)
	}
	in.Progress("vicehook", 0, 0)
	if err = in.viceHook(p.Mods, &r); err != nil {
		return r, err
	}
	in.Progress("obsidian", 0, 0)
	path := filepath.Join(p.Mods, "Obsidian.asi")
	old, e := os.ReadFile(path)
	if e != nil && !os.IsNotExist(e) {
		return r, explain(e)
	}
	if e != nil && disabled(path) {
		return r, ErrOff
	}
	asi, version := in.newest()
	if e != nil || sum(old) != sum(asi) {
		if e = write(path, asi); e != nil {
			return r, e
		}
		r.ObsidianChanged = true
	}
	r.Obsidian = version
	if b := filepath.Join(p.Mods, "Obsidian_banniere.png"); len(in.Banner) > 0 && !isFile(b) {
		if e = write(b, in.Banner); e != nil {
			return r, e
		}
	}
	// L'ancien nom du mod ouvrirait le menu deux fois : mis de cote, pas efface.
	if o := filepath.Join(p.Mods, "ViceGarage.asi"); isFile(o) {
		if e = os.Rename(o, o+".off"); e != nil {
			return r, fmt.Errorf("%w: %v", ErrLocked, e)
		}
		r.OldRemoved = true
	}
	return r, nil
}

// Installed : le mod est-il deja en place ?
func Installed(p Port) bool { return hasHook(p.Mods) && isFile(filepath.Join(p.Mods, "Obsidian.asi")) }

// HookStarted : ViceHook a ecrit son journal depuis "since", donc le port l'a charge.
func HookStarted(p Port, since time.Time) bool {
	s, e := os.Stat(filepath.Join(p.Mods, "ViceHook.log"))
	return e == nil && s.ModTime().After(since)
}

// Config : le choix du joueur, garde d'une fois sur l'autre.
type Config struct {
	Lang  string `json:"lang"`
	Ports []Port `json:"ports"`
	Index int    `json:"index"`
}

func LoadConfig(dir string) (c Config) {
	b, e := os.ReadFile(filepath.Join(dir, "config.json"))
	if e == nil && json.Unmarshal(b, &c) != nil {
		c = Config{}
	}
	keep := c.Ports[:0]
	for _, p := range c.Ports {
		if isFile(p.Exe) {
			keep = append(keep, p)
		}
	}
	c.Ports = keep
	if c.Index < 0 || c.Index >= len(c.Ports) {
		c.Index = 0
	}
	return
}
func (c Config) Save(dir string) {
	os.MkdirAll(dir, 0o755)
	if b, e := json.MarshalIndent(c, "", " "); e == nil {
		write(filepath.Join(dir, "config.json"), b)
	}
}
