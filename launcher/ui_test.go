package main

import (
	"bytes"
	"image/png"
	"os"
	"strings"
	"testing"
)

func TestTexts(t *testing.T) {
	b, _ := os.ReadFile("data/Obsidian_banniere.png")
	im, e := png.Decode(bytes.NewReader(b))
	if e != nil {
		t.Fatal(e)
	}
	for _, s := range []float64{1, 1.5} {
		p := newPainter(s, im)
		for k, v := range texts {
			for l, x := range v {
				if x == "" {
					t.Fatal(k)
				}
				for _, r := range x {
					if i, _ := p.regular.GlyphIndex(nil, r); i == 0 && r != '\n' {
						t.Fatalf("lettre absente %q dans %s", r, k)
					}
				}
				if n := len(p.wrap(x, 14, winW-56)); n > 3 {
					t.Fatal(k, n)
				}
				_ = l
			}
		}
		for l := range langs {
			for _, k := range []string{"install", "play"} {
				if p.width(tr(l, k), 19, true) > p.px(420) {
					t.Fatal(k)
				}
			}
			if p.width(tr(l, "choose"), 14, true) > p.px(112) || p.width(tr(l, "foot"), 11, false) > p.px(570) {
				t.Fatal(l)
			}
		}
	}
	p := newPainter(1.5, im)
	shot := func(n string, v view) {
		i, bs := p.paint(v)
		if v.busy && hit(bs, 360, 415) != "" {
			t.Fatal("bouton actif pendant l'installation")
		}
		f, _ := os.Create("/tmp/ui_" + n + ".png")
		png.Encode(f, i)
		f.Close()
	}
	shot("fr", view{lang: 0, name: "tequila-win64", path: `C:\Jeu\GTA 6\tequila-win64\mods`, status: tr(0, "ready"), version: "1.1.0", progress: -1, count: 2, hover: "main"})
	shot("ru", view{lang: 2, name: "VODKA", path: `C:\Users\` + strings.Repeat("long", 20) + `\AppData\Local\VODKA\mods`, status: tr(2, "notloaded"), version: "1.1.0", busy: true, progress: .42, count: 1})
}
