package core

import (
	"archive/zip"
	"bytes"
	"encoding/json"
	"errors"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func put(t *testing.T, body string, parts ...string) string {
	p := filepath.Join(parts...)
	os.MkdirAll(filepath.Dir(p), 0o755)
	if e := os.WriteFile(p, []byte(body), 0o644); e != nil {
		t.Fatal(e)
	}
	return p
}
func read(p string) string { b, _ := os.ReadFile(p); return string(b) }
func zipOf(files map[string]string) []byte {
	var b bytes.Buffer
	w := zip.NewWriter(&b)
	for n, c := range files {
		f, _ := w.Create(n)
		f.Write([]byte(c))
	}
	w.Close()
	return b.Bytes()
}

type fake struct {
	*Installer
	zipSum, dllSum, tag, digest string
	down                        bool
	hits                        int
}

func setup(t *testing.T) *fake {
	f := &fake{tag: "v1.0.0"}
	z := zipOf(map[string]string{"bin/ViceHook.dll": "HOOK-NEW", "LICENSE": "mit", "NOTICE.md": "credits", "bin/ViceMenu.asi": "MENU"})
	o := zipOf(map[string]string{"Obsidian.asi": "ASI-2"})
	f.zipSum, f.dllSum, f.digest = sum(z), sum([]byte("HOOK-NEW")), "sha256:"+sum(o)
	var s *httptest.Server
	s = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if f.down {
			w.WriteHeader(500)
			return
		}
		switch r.URL.Path {
		case "/bundle":
			json.NewEncoder(w).Encode(map[string]any{"schema": 1, "version": "0.38.0", "zip": map[string]any{"url": s.URL + "/zip", "sha256": f.zipSum}, "files": []any{map[string]string{"path": "bin/ViceHook.dll", "sha256": f.dllSum}}})
		case "/zip":
			f.hits++
			w.Write(z)
		case "/rel":
			json.NewEncoder(w).Encode(map[string]any{"tag_name": f.tag, "assets": []any{map[string]string{"name": "Obsidian-" + strings.TrimPrefix(f.tag, "v") + ".zip", "digest": f.digest, "browser_download_url": s.URL + "/obs"}}})
		case "/obs":
			w.Write(o)
		}
	}))
	t.Cleanup(s.Close)
	f.Installer = NewInstaller(t.TempDir())
	f.BundleURL, f.ReleaseURL = s.URL+"/bundle", s.URL+"/rel"
	f.Asi, f.Version, f.Banner = []byte("ASI-1"), "1.1.0", []byte("PNG")
	return f
}

func TestInstall(t *testing.T) {
	f := setup(t)
	mods := filepath.Join(t.TempDir(), "port", "mods")
	p := Port{Mods: mods}
	r, e := f.Install(p)
	if e != nil || !r.HookChanged || !r.ObsidianChanged || r.ViceHook != "0.38.0" || r.Obsidian != "1.1.0" {
		t.Fatal(r, e)
	}
	if read(mods+"/ViceHook.dll") != "HOOK-NEW" || read(mods+"/Obsidian.asi") != "ASI-1" || read(mods+"/ViceHook-LICENSE") != "mit" || !Installed(p) {
		t.Fatal("fichiers")
	}
	if isFile(mods + "/ViceMenu.asi") {
		t.Fatal("un autre menu a ete installe")
	}
	// deuxieme fois : rien ne change, rien n'est telecharge, les fichiers du joueur restent
	put(t, "voitures", mods, "Obsidian.asi.garage.txt")
	put(t, "ma banniere", mods, "Obsidian_banniere.png")
	r, e = f.Install(p)
	if e != nil || r.HookChanged || r.ObsidianChanged || f.hits != 1 || read(mods+"/Obsidian_banniere.png") != "ma banniere" || read(mods+"/Obsidian.asi.garage.txt") != "voitures" {
		t.Fatal(r, e, f.hits)
	}
	// nouvelle version sur GitHub
	f.tag = "v1.2.0"
	r, e = f.Install(p)
	if e != nil || r.Obsidian != "1.2.0" || read(mods+"/Obsidian.asi") != "ASI-2" {
		t.Fatal(r, e)
	}
	// fichier trafique : refuse, on garde la version du launcher
	f.digest = "sha256:" + strings.Repeat("0", 64)
	r, e = f.Install(p)
	if e != nil || r.Obsidian != "1.1.0" {
		t.Fatal(r, e)
	}
	// hors ligne
	f.down = true
	if r, e = f.Install(p); e != nil || r.Obsidian != "1.1.0" {
		t.Fatal(r, e)
	}
	if _, e = f.Install(Port{Mods: filepath.Join(t.TempDir(), "mods")}); !errors.Is(e, ErrNetwork) {
		t.Fatal(e)
	}
	left, _ := filepath.Glob(mods + "/*tmp")
	if len(left) > 0 {
		t.Fatal(left)
	}
}

func TestHookRules(t *testing.T) {
	f := setup(t)
	mods := filepath.Join(t.TempDir(), "port", "mods")
	p := Port{Mods: mods}
	// celui d'un autre projet : intact
	put(t, "AUTRE", mods, "ViceHook.dll")
	put(t, "VIEUX", mods, "ViceGarage.asi")
	r, e := f.Install(p)
	if e != nil || !r.HookForeign || read(mods+"/ViceHook.dll") != "AUTRE" || !r.OldRemoved || isFile(mods+"/ViceGarage.asi") || read(mods+"/ViceGarage.asi.off") != "VIEUX" {
		t.Fatal(r, e)
	}
	// officiel plus ancien : remplace, copie gardee
	officialList += "\n" + sum([]byte("HOOK-OLD")) + " 0.20.0\n" + sum([]byte("HOOK-FUTUR")) + " 0.99.0\n"
	put(t, "HOOK-OLD", mods, "ViceHook.dll")
	r, e = f.Install(p)
	if e != nil || !r.HookChanged || read(filepath.Dir(mods)+"/ViceHook-backup/ViceHook-0.20.0.dll") != "HOOK-OLD" {
		t.Fatal(r, e)
	}
	// plus recent : garde
	put(t, "HOOK-FUTUR", mods, "ViceHook.dll")
	if r, e = f.Install(p); e != nil || r.HookChanged || r.ViceHook != "0.99.0" {
		t.Fatal(r, e)
	}
	// desactive par le joueur
	os.Rename(mods+"/ViceHook.dll", mods+"/ViceHook.dll.off")
	if _, e = f.Install(p); !errors.Is(e, ErrOff) {
		t.Fatal(e)
	}
	// mauvaise empreinte : rien n'est ecrit
	other := filepath.Join(t.TempDir(), "mods")
	f.zipSum = strings.Repeat("0", 64)
	if _, e = f.Install(Port{Mods: other}); !errors.Is(e, ErrChecksum) || isFile(other+"/ViceHook.dll") {
		t.Fatal(e)
	}
	if _, e = f.Install(Port{Mods: other, Bad: true}); !errors.Is(e, ErrManual) {
		t.Fatal(e)
	}
}

func TestFind(t *testing.T) {
	disk, home := t.TempDir(), t.TempDir()
	env := Env{Local: filepath.Join(home, "Local"), Roaming: filepath.Join(home, "Roaming")}
	put(t, "", disk, "Jeu", "GTA 6", "tequila-win64", "tequila.exe")
	put(t, "", disk, "Jeu", "GTA 6", "tequila-win64", "uninstall.exe")
	put(t, "", disk, "Jeu", "GTA 6", "tequila-win64", "mods", "ViceHook.dll")
	put(t, "", disk, "larp", "bin", "larp.exe")
	put(t, "", disk, "larp", "larp-launcher.exe")
	put(t, "", disk, "v", "victory.exe")
	put(t, "", disk, "k", "kelvaroq-engine.exe")
	put(t, "", disk, "Windows", "vodka.exe")
	put(t, "", env.Local, "VODKA", "vodka.exe")
	got := map[string]Port{}
	list := Find([]string{disk}, env, 5*time.Second, nil)
	for _, p := range list {
		got[p.Name] = p
	}
	if len(list) != 5 {
		t.Fatalf("%+v", list)
	}
	q := got["tequila-win64"]
	if list[0].Name != q.Name || filepath.Base(q.Exe) != "tequila.exe" || q.Mods != filepath.Join(disk, "Jeu", "GTA 6", "tequila-win64", "mods") {
		t.Fatalf("%+v", q)
	}
	if l := got["larp"]; l.Mods != filepath.Join(disk, "larp", "mods") || filepath.Base(l.Exe) != "larp-launcher.exe" {
		t.Fatalf("%+v", l)
	}
	if got["VIctory"].Mods != filepath.Join(env.Local, "victory", "mods") || got["VODKA"].Mods != filepath.Join(env.Local, "VODKA", "mods") || !got["Kelvaroq"].Bad || !list[4].Bad {
		t.Fatalf("%+v", list)
	}
	if p, ok := FromExe(filepath.Join(disk, "larp", "larp-launcher.exe"), env); !ok || p.Name != "larp" || filepath.Base(p.Exe) != "larp-launcher.exe" {
		t.Fatalf("%+v %v", p, ok)
	}
	if _, ok := FromExe(put(t, "", disk, "x", "truc.exe"), env); ok {
		t.Fatal("dossier inconnu accepte sans demander")
	}
	// dossier en plus de VODKA
	ex := filepath.Join(disk, "extra")
	put(t, "", ex, "ViceHook.dll")
	b, _ := json.Marshal(map[string]any{"paths": map[string]string{"modsDir": ex}})
	put(t, string(b), env.Roaming, "app.skuza.vodka", "launcher-config.json")
	if p, _ := FromExe(filepath.Join(env.Local, "VODKA", "vodka.exe"), env); p.Mods != ex {
		t.Fatalf("%+v", p)
	}
}

func TestVersions(t *testing.T) {
	if !Newer("v1.10.0", "1.9.9") || Newer("1.1.0", "1.1.0") || Newer("1.0.9", "1.1.0") || !Newer("2", "1.9") {
		t.Fatal()
	}
	d := t.TempDir()
	exe := put(t, "", d, "a.exe")
	Config{Lang: "ru", Ports: []Port{{Exe: "absent.exe"}, {Exe: exe, Name: "ok"}}, Index: 1}.Save(d)
	if c := LoadConfig(d); c.Lang != "ru" || len(c.Ports) != 1 || c.Index != 0 {
		t.Fatalf("%+v", c)
	}
	put(t, "{casse", d, "config.json")
	if c := LoadConfig(d); len(c.Ports) != 0 {
		t.Fatal()
	}
}
