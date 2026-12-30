// Package core : tout ce que fait le launcher, sans la fenetre.
package core

import (
	"encoding/json"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

// Port : un lanceur du jeu trouve sur le PC, et ou il charge ses mods.
type Port struct {
	Name string `json:"name"`
	Exe  string `json:"exe"`  // programme a demarrer ("" : inconnu)
	Mods string `json:"mods"` // dossier mods
	Note string `json:"note"` // cle d'un conseil a afficher ("" : rien a faire)
	Bad  bool   `json:"bad"`  // ce port ne peut pas etre installe automatiquement
}

type Env struct{ Local, Roaming, VictoryHome, DarnerHome, LarpMods string }

func SystemEnv() Env {
	return Env{os.Getenv("LOCALAPPDATA"), os.Getenv("APPDATA"), os.Getenv("VICTORY_HOME"), os.Getenv("DARNER_HOME"), os.Getenv("LARP_MODS_DIR")}
}

func isDir(p string) bool { s, e := os.Stat(p); return p != "" && e == nil && s.IsDir() }
func isFile(p string) bool {
	s, e := os.Stat(p)
	return p != "" && e == nil && s.Mode().IsRegular()
}
func hasHook(mods string) bool { return isFile(filepath.Join(mods, "ViceHook.dll")) }

// Le premier dossier qui a deja ViceHook, sinon le premier qui existe, sinon "fallback".
func pick(fallback string, dirs ...string) string {
	for _, d := range dirs {
		if d != "" && hasHook(d) {
			return d
		}
	}
	for _, d := range dirs {
		if isDir(d) {
			return d
		}
	}
	return fallback
}

var known = map[string]string{
	"larp.exe": "larp", "larp-znver5.exe": "larp", "larp-alderlake.exe": "larp", "larp-nerr.exe": "Nerr",
	"vodka.exe": "VODKA", "vodka-continued.exe": "Vodka Continued", "victory.exe": "VIctory",
	"victory-amd.exe": "Bogdy's VIctory", "victory-nvidia.exe": "Bogdy's VIctory", "victory-intel.exe": "Bogdy's VIctory",
	"foxhound.exe": "foxhound", "darner.exe": "darner",
	"kelvaroq-engine.exe": "Kelvaroq", "kelvaroq.exe": "Kelvaroq", "coroq.exe": "Coroq", "vesper.exe": "Vesper", "leonida.exe": "Leonida",
}

// FromExe : le port auquel appartient ce programme. ok est faux si le dossier mods n'est qu'une supposition.
func FromExe(exe string, env Env) (p Port, ok bool) {
	dir, file := filepath.Split(exe)
	dir = filepath.Clean(dir)
	parent := filepath.Dir(dir)
	own := filepath.Join(dir, "mods")
	lower := strings.ToLower(file)
	name, ok := known[lower]
	if !ok && strings.Contains(lower, "launcher") { // un lanceur : le port est a cote ou dans bin
		for _, d := range []string{dir, filepath.Join(dir, "bin")} {
			for _, f := range exes(d) {
				if _, yes := known[strings.ToLower(f)]; yes {
					if q, good := FromExe(filepath.Join(d, f), env); good {
						q.Exe = exe
						return q, true
					}
				}
			}
		}
	}
	p = Port{Name: name, Exe: exe, Mods: own}
	switch {
	case !ok:
		p.Name = filepath.Base(dir)
		if !isDir(own) && filepath.Base(dir) == "bin" && isDir(filepath.Join(parent, "mods")) {
			p.Mods = filepath.Join(parent, "mods")
		}
		return p, isDir(p.Mods)
	case name == "Kelvaroq" || name == "Coroq":
		p.Bad, p.Note = true, "manuel"
	case name == "Vesper" || name == "Leonida":
		p.Bad, p.Note = true, "sansmods"
	case name == "larp" || name == "Nerr":
		dirs := []string{own}
		above := filepath.Join(parent, "mods")
		if strings.EqualFold(filepath.Base(dir), "bin") || isFile(filepath.Join(parent, "larp-launcher.exe")) || (!isDir(own) && hasHook(above)) {
			dirs = []string{above, own}
		}
		if env.Local != "" {
			dirs = append(dirs, filepath.Join(env.Local, "larp", "mods"))
		}
		p.Mods = pick(dirs[0], dirs...)
		if name == "Nerr" {
			p.Note = "nerr"
		}
	case name == "VODKA":
		home := ""
		if env.Local != "" {
			home = filepath.Join(env.Local, "VODKA", "mods")
		}
		p.Mods = pick(own, vodkaExtra(env), env.LarpMods, own, home)
	case name == "VIctory" || name == "foxhound":
		if isFile(filepath.Join(dir, "game_scarlett_master.exe")) && hasHook(own) {
			p.Name, p.Note = "ReVIctory", "revictory"
			break
		}
		p.Mods = victoryMods(env, own)
	case name == "darner":
		if env.DarnerHome != "" {
			p.Mods = filepath.Join(env.DarnerHome, "mods")
		} else if env.Local != "" {
			p.Mods = filepath.Join(env.Local, "darner", "mods")
		}
	}
	// Si le port a son propre lanceur, c'est lui que le joueur ouvre d'habitude.
	for _, d := range []string{dir, parent} {
		for _, f := range exes(d) {
			l := strings.ToLower(f)
			if strings.Contains(l, "launcher") && !strings.Contains(l, "obsidian") && !p.Bad {
				if d == dir || strings.HasPrefix(l, strings.ToLower(strings.TrimSuffix(file, filepath.Ext(file)))) {
					p.Exe = filepath.Join(d, f)
					return p, true
				}
			}
		}
	}
	return p, true
}

func victoryMods(env Env, own string) string {
	if env.VictoryHome != "" {
		return filepath.Join(env.VictoryHome, "mods")
	}
	if env.Local != "" {
		return filepath.Join(env.Local, "victory", "mods")
	}
	return own
}

// Le dossier de mods en plus que le lanceur de VODKA donne au jeu.
func vodkaExtra(env Env) string {
	b, e := os.ReadFile(filepath.Join(env.Roaming, "app.skuza.vodka", "launcher-config.json"))
	if e != nil {
		return ""
	}
	var c struct{ Paths struct{ ModsDir string } }
	if json.Unmarshal(b, &c) != nil || !filepath.IsAbs(c.Paths.ModsDir) || !isDir(c.Paths.ModsDir) {
		return ""
	}
	return c.Paths.ModsDir
}

func exes(dir string) (out []string) {
	list, _ := os.ReadDir(dir)
	for _, f := range list {
		if !f.IsDir() && strings.EqualFold(filepath.Ext(f.Name()), ".exe") {
			out = append(out, f.Name())
		}
	}
	return
}

var skip = map[string]bool{"windows": true, "$recycle.bin": true, "system volume information": true, "programdata": true, "node_modules": true,
	"recovery": true, "perflogs": true, "appdata": true, ".git": true, "windowsapps": true, "steamapps": true, "winsxs": true, "$windows.~bt": true, "deps": true}

// Find cherche les ports : d'abord les dossiers connus, puis les disques (5 niveaux, "limit" au plus).
// found, s'il est donne, recoit chaque port des qu'il est vu.
func Find(roots []string, env Env, limit time.Duration, found func(Port)) []Port {
	var out []Port
	seen := map[string]bool{}
	add := func(exe string) {
		p, ok := FromExe(exe, env)
		key := strings.ToLower(p.Mods + "|" + p.Name)
		if ok && !seen[key] {
			seen[key] = true
			out = append(out, p)
			if found != nil {
				found(p)
			}
		}
	}
	look := func(dir string) {
		list := exes(dir)
		here := false
		for _, f := range list {
			if _, ok := known[strings.ToLower(f)]; ok {
				add(filepath.Join(dir, f))
				here = true
			}
		}
		// Un port inconnu, mais qui a deja un dossier mods avec ViceHook.
		if !here && hasHook(filepath.Join(dir, "mods")) && len(list) > 0 {
			add(filepath.Join(dir, bestExe(list)))
		}
	}
	if env.Local != "" {
		for _, d := range []string{"VODKA", "larp", "larp/bin", "victory", "darner", "larp-more-better", "larp-more-better/bin", "CNF-Larp-Community", "revictory", "AmericasLauncher/sources/vodka/target/release"} {
			look(filepath.Join(env.Local, filepath.FromSlash(d)))
		}
	}
	end := time.Now().Add(limit)
	type node struct {
		path  string
		depth int
	}
	var queue []node
	for _, r := range roots {
		queue = append(queue, node{r, 0})
	}
	for len(queue) > 0 && time.Now().Before(end) {
		n := queue[0]
		queue = queue[1:]
		if n.depth > 0 {
			look(n.path)
		}
		if n.depth == 5 {
			continue
		}
		list, _ := os.ReadDir(n.path)
		for _, d := range list { // les liens (jonctions) ne sont pas suivis
			if d.IsDir() && d.Type()&os.ModeSymlink == 0 && !skip[strings.ToLower(d.Name())] {
				queue = append(queue, node{filepath.Join(n.path, d.Name()), n.depth + 1})
			}
		}
	}
	Sort(out)
	return out
}

// Sort : ceux qui ont deja ViceHook d'abord, ceux qu'on ne sait pas installer a la fin.
func Sort(out []Port) {
	rank := func(p Port) int {
		if p.Bad {
			return 2
		}
		if hasHook(p.Mods) {
			return 0
		}
		return 1
	}
	sort.SliceStable(out, func(i, j int) bool { return rank(out[i]) < rank(out[j]) })
}

func bestExe(list []string) string {
	score := func(f string) int {
		l := strings.ToLower(f)
		for _, w := range []string{"unins", "crash", "setup", "install", "vicerpf", "update", "obsidian", "game_scarlett"} {
			if strings.Contains(l, w) {
				return -1
			}
		}
		if strings.Contains(l, "launcher") {
			return 1
		}
		return 0
	}
	best := list[0]
	for _, f := range list {
		if score(f) > score(best) {
			best = f
		}
	}
	return best
}
