// Obsidian Launcher : installe ViceHook et Obsidian dans le dossier mods du port, puis lance le jeu.
package main

import (
	"bytes"
	_ "embed"
	"errors"
	"image/png"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"sync"
	"syscall"
	"time"
	"unsafe"

	"obsidian-launcher/core"
)

//go:embed data/Obsidian.asi
var asi []byte

//go:embed data/Obsidian_banniere.png
var bannerPNG []byte

//go:embed data/version.txt
var version string

var (
	user32, gdi32, kernel32 = syscall.NewLazyDLL("user32.dll"), syscall.NewLazyDLL("gdi32.dll"), syscall.NewLazyDLL("kernel32.dll")
	shell32, comdlg32, ole  = syscall.NewLazyDLL("shell32.dll"), syscall.NewLazyDLL("comdlg32.dll"), syscall.NewLazyDLL("ole32.dll")
	postMessage             = user32.NewProc("PostMessageW")
	defProc                 = user32.NewProc("DefWindowProcW")
	setCursor               = user32.NewProc("SetCursor")
	messageBox              = user32.NewProc("MessageBoxW")
)

const wmRedraw = 0x8001 // demande de dessin venue d'une autre tache

type app struct {
	sync.Mutex
	hwnd            uintptr
	view            view
	ports           []core.Port
	index           int
	key             string // cle du texte d'etat, traduite a l'affichage
	extra           string
	bug             bool
	busy, searching bool
	touched         bool // le joueur a deja clique : on ne change plus l'ordre
	progress        float64
	buttons         []button
	cfg             core.Config
	dir             string
	p               *painter
	hand, arrow     uintptr
	pix             []byte
}

var a = &app{progress: -1}

func utf(s string) *uint16 { p, _ := syscall.UTF16PtrFromString(s); return p }
func (a *app) redraw()     { postMessage.Call(a.hwnd, wmRedraw, 0, 0) }
func (a *app) lang() int {
	for i, l := range langs {
		if l == a.cfg.Lang {
			return i
		}
	}
	return 1
}
func (a *app) port() (core.Port, bool) {
	if a.index < len(a.ports) {
		return a.ports[a.index], true
	}
	return core.Port{}, false
}

// Texte d'etat au repos.
func (a *app) idle() {
	a.bug, a.extra = false, ""
	p, ok := a.port()
	switch {
	case !ok && a.searching:
		a.key = ""
	case !ok:
		a.key = "nonehelp"
	case p.Bad:
		a.key, a.bug = p.Note, true
	case p.Note != "":
		a.key = p.Note
	case core.Installed(p):
		a.key = "installed"
	default:
		a.key = "ready"
	}
}

func (a *app) snapshot() view {
	l := a.lang()
	v := view{lang: l, index: a.index, count: min(len(a.ports), 9), busy: a.busy, progress: a.progress, version: version, bug: a.bug, hover: a.view.hover}
	if p, ok := a.port(); ok {
		v.name, v.path, v.bad, v.installed = p.Name, p.Mods, p.Bad, core.Installed(p)
	} else if !a.searching {
		v.none = true
	}
	if a.key != "" {
		v.status = tr(l, a.extra) + tr(l, a.key)
	}
	return v
}

func (a *app) save() {
	a.cfg.Ports, a.cfg.Index = a.ports, a.index
	a.cfg.Save(a.dir)
}

func drives() (out []string) {
	mask, _, _ := kernel32.NewProc("GetLogicalDrives").Call()
	for i := 0; i < 26; i++ {
		root := string(rune('A'+i)) + `:\`
		if mask>>i&1 == 1 {
			if t, _, _ := kernel32.NewProc("GetDriveTypeW").Call(uintptr(unsafe.Pointer(utf(root)))); t == 3 { // disque fixe
				out = append(out, root)
			}
		}
	}
	return
}

func (a *app) search() {
	fresh := len(a.ports) == 0 // rien de memorise : le meilleur port trouve passe en premier
	moved := false
	core.Find(drives(), core.SystemEnv(), 25*time.Second, func(p core.Port) {
		a.Lock()
		defer a.Unlock()
		for _, q := range a.ports { // sans doubler ceux que le joueur a deja choisis
			if strings.EqualFold(p.Mods, q.Mods) {
				return
			}
		}
		if len(a.ports) >= 9 {
			return
		}
		a.ports = append(a.ports, p)
		moved = moved || a.touched
		if fresh && !moved && !a.busy {
			core.Sort(a.ports)
			a.idle()
		}
		a.redraw()
	})
	a.Lock()
	defer a.Unlock()
	a.searching = false
	if len(a.ports) == 0 {
		a.idle()
	}
	a.save()
	a.redraw()
}

func (a *app) install(play bool) {
	a.Lock()
	p, ok := a.port()
	if !ok || a.busy || p.Bad {
		a.Unlock()
		return
	}
	a.busy, a.bug, a.extra, a.key, a.progress = true, false, "", "vicehook", 0
	a.Unlock()
	a.redraw()
	go func() {
		in := core.NewInstaller(a.dir)
		in.Asi, in.Banner, in.Version = asi, bannerPNG, version
		last := time.Time{}
		in.Progress = func(step string, done, total int64) {
			if done > 0 && done != total && time.Since(last) < 50*time.Millisecond {
				return
			}
			last = time.Now()
			a.Lock()
			a.key, a.progress = step, 0
			if total > 0 {
				a.progress = float64(done) / float64(total)
			}
			a.Unlock()
			a.redraw()
		}
		r, err := in.Install(p)
		start := time.Now()
		launched := false
		if err == nil && play {
			launched = run(p.Exe)
		}
		a.Lock()
		a.busy, a.progress = false, -1
		if r.HookForeign {
			a.extra = "foreign"
		}
		switch {
		case err != nil:
			a.bug, a.key = true, "error"
			for _, e := range []error{core.ErrNetwork, core.ErrChecksum, core.ErrLocked, core.ErrDenied, core.ErrOff, core.ErrManual} {
				if errors.Is(err, e) {
					a.key = e.Error()
				}
			}
			if a.key == "error" {
				a.key = err.Error()
			}
		case !play && p.Note != "":
			a.key = p.Note
		case !play:
			a.key = "done"
		case !launched:
			a.bug, a.key = true, "nolaunch"
		default:
			a.key = "starting"
		}
		a.save()
		a.Unlock()
		a.redraw()
		if launched {
			a.watch(p, start)
		}
	}()
}

// Le journal de ViceHook dit si le port a vraiment charge les mods.
func (a *app) watch(p core.Port, start time.Time) {
	for time.Since(start) < 4*time.Minute {
		time.Sleep(time.Second)
		ok := core.HookStarted(p, start)
		a.Lock()
		if a.key != "starting" {
			a.Unlock()
			return
		}
		if ok {
			a.key = "loaded"
			a.Unlock()
			a.redraw()
			return
		}
		a.Unlock()
	}
	a.Lock()
	if a.key == "starting" {
		a.key, a.bug = "notloaded", true
	}
	a.Unlock()
	a.redraw()
}

func run(exe string) bool {
	r, _, _ := shell32.NewProc("ShellExecuteW").Call(0, uintptr(unsafe.Pointer(utf("open"))), uintptr(unsafe.Pointer(utf(exe))), 0, uintptr(unsafe.Pointer(utf(filepath.Dir(exe)))), 1)
	return r > 32
}

// ---- Boites de Windows ----
type openFile struct {
	size                   uint32
	owner, instance        uintptr
	filter, custom         *uint16
	customMax, filterIndex uint32
	file                   *uint16
	fileMax                uint32
	title                  *uint16
	titleMax               uint32
	dir, caption           *uint16
	flags                  uint32
	offset, ext            uint16
	defExt                 *uint16
	data, hook             uintptr
	template               *uint16
	reserved               uintptr
	reserved2, flagsEx     uint32
}

func pickExe(owner uintptr, l int) string {
	name := make([]uint16, 2048)
	f, _ := syscall.UTF16FromString(tr(l, "programs"))
	f = append(f, append(syscall.StringToUTF16("*.exe"), 0)...)
	o := openFile{owner: owner, filter: &f[0], file: &name[0], fileMax: uint32(len(name)), caption: utf(tr(l, "pickexe")), flags: 0x1000 | 0x800 | 8 | 4}
	o.size = uint32(unsafe.Sizeof(o))
	if r, _, _ := comdlg32.NewProc("GetOpenFileNameW").Call(uintptr(unsafe.Pointer(&o))); r == 0 {
		return ""
	}
	return syscall.UTF16ToString(name)
}

func pickDir(owner uintptr, l int) string {
	type browse struct {
		owner, root   uintptr
		name, title   *uint16
		flags         uint32
		callback, arg uintptr
		image         int32
	}
	name := make([]uint16, 2048)
	b := browse{owner: owner, name: &name[0], title: utf(tr(l, "pickdir")), flags: 0x41}
	id, _, _ := shell32.NewProc("SHBrowseForFolderW").Call(uintptr(unsafe.Pointer(&b)))
	if id == 0 {
		return ""
	}
	shell32.NewProc("SHGetPathFromIDListW").Call(id, uintptr(unsafe.Pointer(&name[0])))
	ole.NewProc("CoTaskMemFree").Call(id)
	return syscall.UTF16ToString(name)
}

func (a *app) choose() {
	a.Lock()
	l := a.lang()
	a.Unlock()
	exe := pickExe(a.hwnd, l)
	if exe == "" {
		return
	}
	p, ok := core.FromExe(exe, core.SystemEnv())
	if !ok {
		r, _, _ := messageBox.Call(a.hwnd, uintptr(unsafe.Pointer(utf(tr(l, "askmods")+p.Mods))), uintptr(unsafe.Pointer(utf("Obsidian Launcher"))), 0x24)
		if r != 6 {
			if p.Mods = pickDir(a.hwnd, l); p.Mods == "" {
				return
			}
		}
	}
	a.Lock()
	keep := []core.Port{p} // le choix du joueur passe en premier
	for _, q := range a.ports {
		if !strings.EqualFold(q.Mods, p.Mods) && len(keep) < 9 {
			keep = append(keep, q)
		}
	}
	a.ports, a.index = keep, 0
	a.idle()
	a.save()
	a.Unlock()
	a.redraw()
}

func (a *app) click(id string) {
	if id == "" {
		return
	}
	a.Lock()
	a.touched = true
	a.Unlock()
	switch id {
	case "main":
		a.install(true)
		return
	case "only":
		a.install(false)
		return
	case "choose":
		a.choose()
		return
	}
	a.Lock()
	defer a.Unlock()
	switch {
	case strings.HasPrefix(id, "lang"):
		a.cfg.Lang = langs[id[4]-'0']
	case id == "prev" && len(a.ports) > 0:
		a.index = (a.index + len(a.ports) - 1) % len(a.ports)
		a.idle()
	case id == "next" && len(a.ports) > 0:
		a.index = (a.index + 1) % len(a.ports)
		a.idle()
	default:
		return
	}
	a.save()
	a.redraw()
}

// ---- Fenetre ----
type rect struct{ l, t, r, b int32 }

func (a *app) paint(hwnd uintptr) {
	var ps struct {
		dc            uintptr
		erase         int32
		r             rect
		restore, incr int32
		pad           [32]byte
	}
	dc, _, _ := user32.NewProc("BeginPaint").Call(hwnd, uintptr(unsafe.Pointer(&ps)))
	a.Lock()
	im, bs := a.p.paint(a.snapshot())
	a.buttons = bs
	a.Unlock()
	w, h := im.Rect.Dx(), im.Rect.Dy()
	if len(a.pix) != w*h*4 {
		a.pix = make([]byte, w*h*4)
	}
	for i := 0; i < len(a.pix); i += 4 {
		a.pix[i], a.pix[i+1], a.pix[i+2] = im.Pix[i+2], im.Pix[i+1], im.Pix[i]
	}
	bi := struct {
		size         uint32
		w, h         int32
		planes, bits uint16
		comp, image  uint32
		x, y         int32
		used, needed uint32
	}{size: 40, w: int32(w), h: -int32(h), planes: 1, bits: 32}
	gdi32.NewProc("SetDIBitsToDevice").Call(dc, 0, 0, uintptr(w), uintptr(h), 0, 0, 0, uintptr(h), uintptr(unsafe.Pointer(&a.pix[0])), uintptr(unsafe.Pointer(&bi)), 0)
	user32.NewProc("EndPaint").Call(hwnd, uintptr(unsafe.Pointer(&ps)))
}

func (a *app) at(l uintptr) string {
	return hit(a.buttons, float64(int16(l))/a.p.scale, float64(int16(l>>16))/a.p.scale)
}

func proc(hwnd, msg, w, l uintptr) uintptr {
	switch msg {
	case 0x0F: // WM_PAINT
		a.paint(hwnd)
		return 0
	case 0x14: // WM_ERASEBKGND
		return 1
	case wmRedraw:
		user32.NewProc("InvalidateRect").Call(hwnd, 0, 0)
		return 0
	case 0x200: // WM_MOUSEMOVE
		a.Lock()
		id := a.at(l)
		changed := id != a.view.hover
		a.view.hover = id
		a.Unlock()
		if changed {
			t := struct {
				size, flags uint32
				hwnd        uintptr
				time        uint32
			}{flags: 2, hwnd: hwnd}
			t.size = uint32(unsafe.Sizeof(t))
			user32.NewProc("TrackMouseEvent").Call(uintptr(unsafe.Pointer(&t)))
			a.redraw()
		}
		return 0
	case 0x2A3: // WM_MOUSELEAVE
		a.Lock()
		a.view.hover = ""
		a.Unlock()
		a.redraw()
		return 0
	case 0x20: // WM_SETCURSOR
		if l&0xFFFF == 1 {
			a.Lock()
			c := a.arrow
			if a.view.hover != "" {
				c = a.hand
			}
			a.Unlock()
			setCursor.Call(c)
			return 1
		}
	case 0x202: // WM_LBUTTONUP
		a.Lock()
		id := a.at(l)
		a.Unlock()
		a.click(id)
		return 0
	case 0x100: // WM_KEYDOWN : Entree
		if w == 13 {
			a.click("main")
		}
		return 0
	case 2: // WM_DESTROY
		user32.NewProc("PostQuitMessage").Call(0)
		return 0
	}
	r, _, _ := defProc.Call(hwnd, msg, w, l)
	return r
}

func main() {
	runtime.LockOSThread()
	version = strings.TrimSpace(version)
	name := utf("ObsidianLauncher")
	// Une seule fenetre : la deuxieme montre la premiere.
	kernel32.NewProc("CreateMutexW").Call(0, 0, uintptr(unsafe.Pointer(name)))
	if h, _, _ := user32.NewProc("FindWindowW").Call(uintptr(unsafe.Pointer(name)), 0); h != 0 {
		user32.NewProc("ShowWindow").Call(h, 9)
		user32.NewProc("SetForegroundWindow").Call(h)
		return
	}
	ole.NewProc("OleInitialize").Call(0)
	a.dir = filepath.Join(os.Getenv("LOCALAPPDATA"), "ObsidianLauncher")
	a.cfg = core.LoadConfig(a.dir)
	a.ports, a.index = a.cfg.Ports, a.cfg.Index
	if a.cfg.Lang == "" {
		a.cfg.Lang = "en"
		if l, _, _ := kernel32.NewProc("GetUserDefaultUILanguage").Call(); l&0x3FF == 0x0C {
			a.cfg.Lang = "fr"
		} else if l&0x3FF == 0x19 {
			a.cfg.Lang = "ru"
		}
	}
	a.searching = true
	a.idle()

	banner, err := png.Decode(bytes.NewReader(bannerPNG))
	if err != nil {
		panic(err)
	}
	dc, _, _ := user32.NewProc("GetDC").Call(0)
	dpi, _, _ := gdi32.NewProc("GetDeviceCaps").Call(dc, 88)
	user32.NewProc("ReleaseDC").Call(0, dc)
	scale := float64(dpi) / 96
	metric := func(i uintptr) float64 { r, _, _ := user32.NewProc("GetSystemMetrics").Call(i); return float64(r) }
	sw, sh := metric(0), metric(1)
	scale = max(0.75, min(scale, sw*0.95/winW, sh*0.85/winH))
	a.p = newPainter(scale, banner)

	inst, _, _ := kernel32.NewProc("GetModuleHandleW").Call(0)
	load := user32.NewProc("LoadCursorW")
	a.arrow, _, _ = load.Call(0, 32512)
	a.hand, _, _ = load.Call(0, 32649)
	icon, _, _ := user32.NewProc("LoadIconW").Call(inst, 1)
	wc := struct {
		size, style        uint32
		proc               uintptr
		clsExtra, wndExtra int32
		inst, icon, cursor uintptr
		brush              uintptr
		menu, class        *uint16
		small              uintptr
	}{proc: syscall.NewCallback(proc), inst: inst, icon: icon, small: icon, class: name}
	wc.size = uint32(unsafe.Sizeof(wc))
	user32.NewProc("RegisterClassExW").Call(uintptr(unsafe.Pointer(&wc)))
	const style = 0x00CA0000 // titre, menu systeme, reduire ; taille fixe
	r := rect{0, 0, int32(a.p.px(winW)), int32(a.p.px(winH))}
	user32.NewProc("AdjustWindowRect").Call(uintptr(unsafe.Pointer(&r)), style, 0)
	w, h := uintptr(r.r-r.l), uintptr(r.b-r.t)
	x, y := uintptr(max(0, (int(sw)-int(w))/2)), uintptr(max(0, (int(sh)-int(h))/2))
	a.hwnd, _, _ = user32.NewProc("CreateWindowExW").Call(0, uintptr(unsafe.Pointer(name)), uintptr(unsafe.Pointer(utf("Obsidian Launcher"))), style, x, y, w, h, 0, 0, inst, 0)
	if a.hwnd == 0 {
		messageBox.Call(0, uintptr(unsafe.Pointer(utf("CreateWindow"))), uintptr(unsafe.Pointer(utf("Obsidian Launcher"))), 0x10)
		return
	}
	dark := int32(1) // barre de titre sombre
	syscall.NewLazyDLL("dwmapi.dll").NewProc("DwmSetWindowAttribute").Call(a.hwnd, 20, uintptr(unsafe.Pointer(&dark)), 4)
	user32.NewProc("ShowWindow").Call(a.hwnd, 5)
	go a.search()
	var m struct {
		hwnd    uintptr
		msg     uint32
		w, l    uintptr
		time    uint32
		x, y    int32
		private uint32
	}
	get, translate, dispatch := user32.NewProc("GetMessageW"), user32.NewProc("TranslateMessage"), user32.NewProc("DispatchMessageW")
	for {
		if r, _, _ := get.Call(uintptr(unsafe.Pointer(&m)), 0, 0, 0); int32(r) <= 0 {
			break
		}
		translate.Call(uintptr(unsafe.Pointer(&m)))
		dispatch.Call(uintptr(unsafe.Pointer(&m)))
	}
}
