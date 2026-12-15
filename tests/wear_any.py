#!/usr/bin/env python3
"""Test the wardrobe fit option.

The real wd_garment_arg (wear.inc) over stand-ins: with wear_any=1 a garment made for the other body with no cut of
this body's goes on as it is (no "No matching fit"); a matching cut is still preferred; a piece with no kit is still
refused (nothing to put on); wear_any=0 is as before. Plus wiring: the ini key, the list for anyone, people's outfits and
stock pieces without a sex filter, the wardrobe note."""
import pathlib, re, subprocess, sys, tempfile

root = pathlib.Path(__file__).resolve().parents[1]
src = root / 'source' / 'src'
wear = (src / 'wear.inc').read_text()
wear_ui = (src / 'wear_ui.inc').read_text()
creator = (src / 'creator.inc').read_text()
plugin = (src / 'plugin.cpp').read_text()


def fn(text, head):
    i = text.index(head)
    j = text.index('{', i)
    d = 0
    for k in range(j, len(text)):
        d += text[k] == '{'
        d -= text[k] == '}'
        if d == 0:
            return text[i:k + 1]
    raise SystemExit('unbalanced ' + head)


checks = 0


def must(text, s, what):
    global checks
    if s not in text:
        raise SystemExit('FAIL wiring: ' + what)
    checks += 1


must(plugin, 'else if (k == "wear_any") c.wear_any = on;', 'ini key read')
must(plugin, 'bool wear_any = true;', 'on by default')
must(plugin, '"wear_any=1\\n"', 'default ini has it')
must(plugin, 'g_wd_wear_any = g_cfg.wear_any;', 'config reaches the wardrobe')
must(wear_ui, 'int wd_ui_sex() { return g_wd_all || dv2_on() || g_wd_wear_any ? 0 : wd_body_sex(); }', 'lists every piece')
must(wear_ui, 'return !g_pe.on && body && (g_wd_wear_any || wd_fits_sex(x.sex, body));', 'stock pieces listed for anyone')
must(wear_ui, '(g_wd_wear_any || wd_fits_sex(x.sex, body)) && x.h == s.item', 'stock pieces go on anyone')
must(wear_ui, 'else if (!wheel && !g_wd_wear_any)', 'no For this body / Both sexes chip with wear_any')
must(creator, 'if (!g_wd_wear_any && !wd_fits_sex(x.sex, sex))', "people's outfits: their whole outfit")
must(creator, "if ((!g_wd_wear_any && !wd_fits_sex(o.sex, body))", "people's outfits listed for anyone")
if 'did not fit' in fn(wear_ui, 'bool wd_check_fitting('):
    raise SystemExit('FAIL wiring: the wardrobe still says a piece did not fit')
checks += 1

garg = fn(wear, 'int wd_garment_arg(int arg, int body)')
CPP = r'''
#include <cstdint>
#include <cstdio>
#include <map>
#include <vector>
namespace wd { struct Piece { uint16_t name; uint8_t cat, var, sex; }; }
// catalog: 0 a men's shirt with a women's cut (1), 2 a men's-only jacket, 3 a women's top, 4 a men's shirt with no kit,
// 5 a nameless men's piece
wd::Piece PIECES_[] = {{10, 1, 0, 1}, {10, 1, 0, 2}, {11, 3, 0, 1}, {12, 1, 0, 2}, {13, 1, 0, 1}, {0, 1, 0, 1}};
namespace wd { Piece* const PIECES = PIECES_; constexpr size_t N = 6; }
struct WdExtra { uint32_t h; uint8_t sex; };
std::vector<WdExtra> g_wd_extra = {{0x500, 1}, {0x501, 2}};
constexpr int WD_XARG = 100000;
bool g_wd_wear_any = true;
bool wd_garment(int k) { return k >= 0 && k <= 16; }
bool wd_arg_ok(int a) { return (a >= 0 && a < int(wd::N)) || (a >= WD_XARG && a < WD_XARG + int(g_wd_extra.size())); }
bool wd_arg_extra(int a) { return a >= WD_XARG; }
int wd_arg_kind(int a) { return a >= WD_XARG ? 1 : wd::PIECES[a].cat; }
inline bool wd_fits_sex(uint8_t piece_sex, int sex) { return piece_sex == 0 || sex == 0 || (sex == 2 && piece_sex == 1) || (sex == 1 && piece_sex == 2); }
bool wd_fits(const wd::Piece& p, int sex) { return wd_fits_sex(p.sex, sex); }
bool wd_usable(const wd::Piece& p) { return &p - wd::PIECES != 4; }
bool wd_extra_usable(uint32_t) { return true; }
// range-for over wd::PIECES in the real code
namespace wd { inline Piece* begin_() { return PIECES; } }
''' + garg.replace('for (const auto& q : wd::PIECES)', 'for (const auto& q : PIECES_)') + r'''
int fails = 0, n = 0;
void expect(bool ok, const char* what) { ++n; if (!ok) { ++fails; printf("FAIL %s\n", what); } }
int main()
{
    const int WOMAN = 1, MAN = 2;
    expect(wd_garment_arg(0, MAN) == 0, "a man's shirt on a man: itself");
    expect(wd_garment_arg(0, WOMAN) == 1, "a man's shirt on a woman: her cut of it (Matching fit)");
    expect(wd_garment_arg(2, WOMAN) == 2, "wear_any: a man's jacket with no women's cut goes on Lucia as it is");
    expect(wd_garment_arg(3, MAN) == 3, "wear_any: a women's top goes on Jason as it is");
    expect(wd_garment_arg(5, WOMAN) == 5, "wear_any: a nameless men's piece goes on as it is");
    expect(wd_garment_arg(4, WOMAN) == -1, "a piece with no kit: still nothing to put on");
    expect(wd_garment_arg(WD_XARG + 0, WOMAN) == WD_XARG + 0, "wear_any: a man's own piece (people) on Lucia");
    g_wd_wear_any = false;
    expect(wd_garment_arg(2, WOMAN) == -1, "wear_any=0: as before, no matching fit");
    expect(wd_garment_arg(3, MAN) == -1, "wear_any=0: a women's top refused on Jason");
    expect(wd_garment_arg(0, WOMAN) == 1, "wear_any=0: the matching cut still used");
    expect(wd_garment_arg(WD_XARG + 0, WOMAN) == -1, "wear_any=0: a man's own piece refused on Lucia");
    printf("wear_any: %d checks, %d failed\n", n, fails);
    return fails != 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    c = pathlib.Path(d) / 'w.cpp'
    c.write_text(CPP)
    exe = pathlib.Path(d) / 'w'
    subprocess.run(['clang++', '-std=c++20', '-O1', '-Wall', '-fsanitize=address,undefined', str(c), '-o', str(exe)], check=True)
    r = subprocess.run([str(exe)], capture_output=True, text=True)
    print(r.stdout.strip())
    if r.returncode:
        sys.exit('FAIL wear_any behaviour')
print(f'PASS wear_any: any clothes on anyone, matching cut preferred, no-kit refused, 0 = as before ({checks} wiring checks)')
