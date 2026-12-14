#include "ui/theme.h"

namespace ui {
namespace {
std::vector<Theme> makeThemes() {
    std::vector<Theme> t;
    t.push_back({
        "night", "Ночь", "Морская глубина, мята и латунь",
        hex(0x0c171c), hex(0x14252a), hex(0x20363b), hex(0x32494c),
        hex(0xf8f5e9), hex(0xa6bfbd),
        hex(0xf4ca86), hex(0x291e0c),
        hex(0x39453d), hex(0xffe6bd),
        hex(0x20363b), hex(0xf4ca86), hex(0x291e0c),
        hex(0x77ddbf), hex(0xff9989),
        hex(0xece7d4), hex(0x71928c), hex(0xfbb353, 180), hex(0xffcf6e, 195),
    });
    t.push_back({
        "wood", "Дерево", "Орех и тёплая бумага",
        hex(0xeee9df), hex(0xfffcf6), hex(0xebe4d8), hex(0xd8cebc),
        hex(0x30291e), hex(0x715f4e),
        hex(0x774524), hex(0xfff9ed),
        hex(0xf5dfbd), hex(0x542b11),
        hex(0xe7d9c1), hex(0x493122), hex(0xfffaf1),
        hex(0x266449), hex(0xa32a25),
        hex(0xf0d9b5), hex(0xb58863), hex(0xfecc58, 174), hex(0x72954d, 150),
    });
    t.push_back({
        "arena", "Арена", "Графит с огненным акцентом",
        hex(0x121216), hex(0x1d1e25), hex(0x2a2a35), hex(0x3e3d49),
        hex(0xf9f8f7), hex(0xb8b8c5),
        hex(0xff8857), hex(0x29130b),
        hex(0x512d23), hex(0xffc198),
        hex(0x2a2a35), hex(0xff8857), hex(0x29130b),
        hex(0x6edd9b), hex(0xff8278),
        hex(0xe5e5ea), hex(0x737380), hex(0xff8a4c, 160), hex(0xff9563, 153),
    });
    return t;
}

}

const std::vector<Theme>& themes() {
    static const std::vector<Theme> t = makeThemes();
    return t;
}

const Theme& themeById(const std::string& id) {
    for (const Theme& t : themes())
        if (t.id == id) return t;
    return themes().front();
}

const std::vector<BoardPalette>& boardPalettes() {
    static const std::vector<BoardPalette> p = {
        {"theme", "Как в теме", {}, {}, {}},
        {"green", "Зелёная", hex(0xeeeed2), hex(0x769656), hex(0xf6f669, 140)},
        {"brown", "Коричневая", hex(0xf0d9b5), hex(0xb58863), hex(0xcdd25a, 150)},
        {"blue", "Синяя", hex(0xdee3e6), hex(0x8ca2ad), hex(0x9bc700, 120)},
        {"gray", "Серая", hex(0xd6d6d6), hex(0x8a8a8a), hex(0xf0c850, 120)},
        {"purple", "Фиолетовая", hex(0xe8e0f5), hex(0x8877b7), hex(0xf0c850, 120)},
    };
    return p;
}

Theme withBoardPalette(const Theme& t, const std::string& paletteId) {
    Theme r = t;
    for (const BoardPalette& p : boardPalettes()) {
        if (p.id != paletteId || p.id == "theme") continue;
        r.light = p.light;
        r.dark = p.dark;
        if (p.lastMove.a) r.lastMove = p.lastMove;
    }
    return r;
}

Color fade(Color c, float alpha) {
    c.a = (unsigned char)(c.a * alpha);
    return c;
}

Color mix(Color a, Color b, float t) {
    auto m = [t](unsigned char x, unsigned char y) { return (unsigned char)(x + (y - x) * t); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

}
