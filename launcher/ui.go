package main

import (
	"image"
	"image/color"
	"image/draw"
	"strings"

	xdraw "golang.org/x/image/draw"
	"golang.org/x/image/font"
	"golang.org/x/image/font/gofont/gobold"
	"golang.org/x/image/font/gofont/goregular"
	"golang.org/x/image/font/opentype"
	"golang.org/x/image/math/fixed"
	"golang.org/x/image/vector"
)

// La fenetre est dessinee ici, dans une image : la meme partout, sans dependre des controles de Windows.
const winW, winH = 720, 500

type view struct {
	lang, index, count              int
	name, path, status              string
	installed, busy, bad, none, bug bool
	progress                        float64 // -1 : pas de barre
	version                         string
	hover                           string
}
type button struct {
	id string
	r  image.Rectangle // en unites logiques
}

var (
	red    = color.RGBA{0xC8, 0x10, 0x2E, 255}
	redHot = color.RGBA{0xE6, 0x26, 0x44, 255}
	dark   = color.RGBA{0x0D, 0x0B, 0x10, 255}
	panel  = color.RGBA{0x1C, 0x15, 0x1B, 255}
	hot    = color.RGBA{0x33, 0x25, 0x2E, 255}
	white  = color.RGBA{255, 255, 255, 255}
	grey   = color.RGBA{0xB4, 0xA9, 0xB2, 255}
	off    = color.RGBA{0x3A, 0x30, 0x38, 255}
)

type painter struct {
	scale         float64
	regular, bold *opentype.Font
	faces         map[[2]int]font.Face
	banner        image.Image
	head          *image.RGBA // haut de la fenetre, deja mis a l'echelle
}

func newPainter(scale float64, banner image.Image) *painter {
	r, _ := opentype.Parse(goregular.TTF)
	b, _ := opentype.Parse(gobold.TTF)
	return &painter{scale: scale, regular: r, bold: b, faces: map[[2]int]font.Face{}, banner: banner}
}
func (p *painter) px(v float64) int { return int(v*p.scale + 0.5) }
func (p *painter) rect(r image.Rectangle) image.Rectangle {
	return image.Rect(p.px(float64(r.Min.X)), p.px(float64(r.Min.Y)), p.px(float64(r.Max.X)), p.px(float64(r.Max.Y)))
}
func (p *painter) face(size int, bold bool) font.Face {
	k := [2]int{size, 0}
	f := p.regular
	if bold {
		k[1], f = 1, p.bold
	}
	if p.faces[k] == nil {
		p.faces[k], _ = opentype.NewFace(f, &opentype.FaceOptions{Size: float64(size) * p.scale, DPI: 72, Hinting: font.HintingFull})
	}
	return p.faces[k]
}
func (p *painter) round(dst draw.Image, r image.Rectangle, radius float64, c color.Color) {
	q := p.rect(r)
	w, h, a := float32(q.Dx()), float32(q.Dy()), float32(radius*p.scale)
	z := vector.NewRasterizer(q.Dx(), q.Dy())
	const k = 0.4477
	z.MoveTo(a, 0)
	z.LineTo(w-a, 0)
	z.CubeTo(w-a*k, 0, w, a*k, w, a)
	z.LineTo(w, h-a)
	z.CubeTo(w, h-a*k, w-a*k, h, w-a, h)
	z.LineTo(a, h)
	z.CubeTo(a*k, h, 0, h-a*k, 0, h-a)
	z.LineTo(0, a)
	z.CubeTo(0, a*k, a*k, 0, a, 0)
	z.ClosePath()
	z.Draw(dst, q, image.NewUniform(c), image.Point{})
}
func (p *painter) width(s string, size int, bold bool) int {
	return font.MeasureString(p.face(size, bold), s).Ceil()
}

// align : 0 a gauche de x, 1 centre sur x, 2 a droite. y : ligne de base.
func (p *painter) text(dst draw.Image, s string, x, y float64, size int, bold bool, c color.Color, align int) {
	X := p.px(x) - p.width(s, size, bold)*align/2
	d := font.Drawer{Dst: dst, Src: image.NewUniform(c), Face: p.face(size, bold), Dot: fixed.P(X, p.px(y))}
	d.DrawString(s)
}

// Raccourcit au milieu : le debut et la fin d'un chemin sont ce qui compte.
func (p *painter) fit(s string, size int, max float64) string {
	r := []rune(s)
	if p.width(s, size, false) <= p.px(max) {
		return s
	}
	for n := len(r) - 1; n > 6; n-- {
		t := string(r[:n/3]) + "…" + string(r[len(r)-(n-n/3):])
		if p.width(t, size, false) <= p.px(max) {
			return t
		}
	}
	return s
}
func (p *painter) wrap(s string, size int, max float64) (out []string) {
	line := ""
	for _, w := range strings.Fields(s) {
		t := strings.TrimSpace(line + " " + w)
		if line != "" && p.width(t, size, false) > p.px(max) {
			out = append(out, line)
			t = w
		}
		line = t
	}
	return append(out, line)
}

func (p *painter) header() *image.RGBA {
	const h = 236
	r := p.rect(image.Rect(0, 0, winW, h))
	im := image.NewRGBA(r)
	b := p.banner.Bounds()
	need := b.Dx() * h / winW // garde le visage et le nom
	top := b.Min.Y + (b.Dy()-need)/2
	xdraw.CatmullRom.Scale(im, r, p.banner, image.Rect(b.Min.X, top, b.Max.X, top+need), draw.Src, nil)
	fade := r.Dy() / 3
	for y := r.Dy() - fade; y < r.Dy(); y++ {
		a := uint8(255 * (y - r.Dy() + fade + 1) / fade)
		draw.Draw(im, image.Rect(0, y, r.Dx(), y+1), image.NewUniform(color.NRGBA{dark.R, dark.G, dark.B, a}), image.Point{}, draw.Over)
	}
	return im
}

func (p *painter) paint(v view) (*image.RGBA, []button) {
	im := image.NewRGBA(p.rect(image.Rect(0, 0, winW, winH)))
	draw.Draw(im, im.Bounds(), image.NewUniform(dark), image.Point{}, draw.Src)
	if p.head == nil {
		p.head = p.header()
	}
	draw.Draw(im, p.head.Bounds(), p.head, image.Point{}, draw.Src)
	var bs []button
	add := func(id string, r image.Rectangle, on bool) bool {
		if on {
			bs = append(bs, button{id, r})
		}
		return on && v.hover == id
	}
	// langues
	for i, n := range []string{"FR", "EN", "RU"} {
		r := image.Rect(winW-150+i*46, 14, winW-110+i*46, 40)
		c := color.Color(color.NRGBA{13, 11, 16, 200})
		if add("lang"+string(rune('0'+i)), r, true) {
			c = hot
		}
		if i == v.lang {
			c = red
		}
		p.round(im, r, 6, c)
		p.text(im, n, float64(r.Min.X+20), 32, 13, true, white, 1)
	}
	// port
	card := image.Rect(24, 246, winW-24, 316)
	p.round(im, card, 10, panel)
	x := 44.0
	if v.count > 1 && !v.busy {
		for i, id := range []string{"prev", "next"} {
			r := image.Rect(36+i*30, 266, 62+i*30, 296)
			c := color.Color(off)
			if add(id, r, true) {
				c = red
			}
			p.round(im, r, 6, c)
			p.text(im, []string{"‹", "›"}[i], float64(r.Min.X+13), 287, 20, true, white, 1)
		}
		x = 108
	}
	name := v.name
	if v.none {
		name = tr(v.lang, "none")
	}
	if name == "" {
		name = tr(v.lang, "search")
	}
	if v.count > 1 {
		name += "  (" + string(rune('0'+v.index+1)) + "/" + string(rune('0'+v.count)) + ")"
	}
	p.text(im, p.fit(name, 17, 440), x, 276, 17, true, white, 0)
	p.text(im, p.fit(v.path, 13, 560-x), x, 299, 13, false, grey, 0)
	r := image.Rect(winW-160, 264, winW-40, 298)
	c := color.Color(off)
	if add("choose", r, !v.busy) {
		c = red
	}
	p.round(im, r, 8, c)
	p.text(im, tr(v.lang, "choose"), float64(r.Min.X+60), 286, 14, true, white, 1)
	// etat
	tint := grey
	if v.bug {
		tint = color.RGBA{0xFF, 0x8A, 0x98, 255}
	}
	for i, l := range p.wrap(v.status, 14, winW-56) {
		if i < 3 {
			p.text(im, l, winW/2, float64(343+i*19), 14, false, tint, 1)
		}
	}
	// bouton principal
	main := image.Rect(140, 392, winW-140, 440)
	label := tr(v.lang, "install")
	if v.installed {
		label = tr(v.lang, "play")
	}
	c = red
	on := !v.busy && !v.none && !v.bad && v.name != ""
	if add("main", main, on) {
		c = redHot
	}
	if !on {
		c = off
	}
	if v.busy && v.progress >= 0 {
		p.round(im, main, 10, off)
		fill := main
		fill.Max.X = main.Min.X + 20 + int(float64(main.Dx()-20)*min(v.progress, 1))
		p.round(im, fill, 10, red)
	} else {
		p.round(im, main, 10, c)
	}
	if v.busy {
		label = "…"
		if v.progress > 0 {
			label = percent(v.progress)
		}
	}
	p.text(im, label, winW/2, 423, 19, true, white, 1)
	if on {
		tc := grey
		w := p.width(tr(v.lang, "only"), 13, false)
		half := int(float64(w)/p.scale/2) + 10
		if add("only", image.Rect(winW/2-half, 446, winW/2+half, 470), true) {
			tc = white
		}
		p.text(im, tr(v.lang, "only"), winW/2, 463, 13, false, tc, 1)
	}
	p.text(im, tr(v.lang, "foot"), 24, winH-12, 11, false, color.RGBA{0x80, 0x76, 0x7E, 255}, 0)
	p.text(im, "Obsidian "+v.version, winW-24, winH-12, 11, false, color.RGBA{0x80, 0x76, 0x7E, 255}, 2)
	return im, bs
}

func percent(f float64) string {
	n := int(min(f, 1) * 100)
	s := ""
	for n >= 10 {
		s = string(rune('0'+n%10)) + s
		n /= 10
	}
	return string(rune('0'+n)) + s + " %"
}

func hit(bs []button, x, y float64) string {
	for _, b := range bs {
		if x >= float64(b.r.Min.X) && x < float64(b.r.Max.X) && y >= float64(b.r.Min.Y) && y < float64(b.r.Max.Y) {
			return b.id
		}
	}
	return ""
}
