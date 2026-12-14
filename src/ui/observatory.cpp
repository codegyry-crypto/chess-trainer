#include "ui/observatory.h"
#include "ui/ui.h"

#include <algorithm>
#include <cmath>

namespace ui {
namespace {
void face(Vector2 a, Vector2 b, Vector2 c, Color ink) {
    if ((b.x-a.x)*(c.y-a.y) > (c.x-a.x)*(b.y-a.y)) std::swap(b,c);
    DrawTriangle(a,b,c,ink);
}

void ridge(Rectangle r, const float* heights, int n, Color shade, Color lit, float drift) {
    const float ground = r.y + r.height;
    Vector2 last{r.x - 6 + drift, r.y + heights[0] * r.height};
    for (int i = 1; i < n; ++i) {
        const Vector2 point{r.x - 6 + drift + (r.width + 12) * i / (n - 1), r.y + heights[i]*r.height};
        const Vector2 a{last.x,ground}, b{point.x,ground};
        face(last,a,b,shade);
        face(last,b,point,shade);
        if (point.y < last.y - 2)
            face(last,point,{last.x-0.7f*(point.x-last.x), last.y+(last.y-point.y)*0.55f},lit);
        last = point;
    }
}
}

void star(Vector2 p, float size, Color ink) {
    const Vector2 left{p.x-size,p.y}, right{p.x+size,p.y}, up{p.x,p.y-size*1.35f}, down{p.x,p.y+size*1.35f};
    const float k = size*0.23f;
    face(up,{p.x-k,p.y},{p.x+k,p.y},ink);
    face(down,{p.x-k,p.y},{p.x+k,p.y},ink);
    face(left,{p.x,p.y-k},{p.x,p.y+k},ink);
    face(right,{p.x,p.y-k},{p.x,p.y+k},ink);
}

void knightArt(Texture2D knight, Rectangle r) {
    if (knight.id) DrawTexturePro(knight,{0,0,float(knight.width),float(knight.height)},r,{},0,WHITE);
}

void panorama(Texture2D knight, Rectangle r, float hover) {
    // All decoration stays inside the illustration; no animated hit targets.
    beginClip(r);
    const float time = motion() ? float(std::fmod(GetTime(), 6283.1853)) : 0;
    const float drift = std::sin(time*0.3f);
    const float x = r.x, y = r.y, w = r.width, h = r.height;
    const Color sky = hex(0x102e3a), horizon = hex(0x428681);
    DrawRectangleGradientEx(r, sky, horizon, hex(0xadd2ac), hex(0x225561));
    const Vector2 moon{x + w*0.68f, y + h*0.48f};
    const float radius = h*0.35f;
    DrawCircleGradient(int(moon.x), int(moon.y), h*0.85f, hex(0xfde5a6,100), hex(0xffdfaa,0));
    const Color gold = hex(0xffe6ac);
    for (int i = 0; i < 3; ++i) {
        const float arc = radius + h*(0.08f+i*0.105f);
        DrawRing(moon,arc,arc+0.9f,0,360,144,fade(gold,i == 0 ? 0.62f : 0.25f));
        const float a = -2.04f - i*0.4f + 0.2f*drift;
        DrawCircleV({moon.x + arc*std::cos(a),moon.y + arc*std::sin(a)},1.8f, gold);
    }
    DrawCircleV(moon,radius,hex(0xffdda0));
    DrawCircleV({moon.x + h*0.035f,moon.y+h*0.012f},radius*0.94f,hex(0xffc57f));
    for (int i = 0; i < 43; ++i) {
        const Vector2 p{x+((i*71+13)%109)/109.0f*w, y+((i*41+8)%113)/113.0f*h*0.58f};
        if (std::hypot(p.x-moon.x,p.y-moon.y) < radius) continue;
        const Color ink = fade(gold,0.64f+0.32f*std::sin(time*1.4f+float(i)));
        if (i%7 == 0) star(p,3.8f,ink);
        else DrawCircleV(p,i%4 == 0 ? 1.2f : 0.7f,ink);
    }
    const float far[] = {.48f,.53f,.43f,.57f,.44f,.56f,.58f,.52f,.42f,.47f,.36f,.51f,.54f,.66f,.55f,.5f,.39f,.48f,.38f,.46f,.40f};
    const float mid[] = {.62f,.60f,.70f,.59f,.57f,.47f,.61f,.63f,.73f,.69f,.76f,.65f,.58f,.67f,.54f,.62f,.48f,.65f,.54f};
    const float near[] = {.64f,.69f,.67f,.72f,.81f,.78f,.82f,.86f,.83f,.8f,.84f,.81f,.76f,.64f,.67f,.62f};
    ridge(r,far,int(std::size(far)),hex(0x528783),hex(0x80afa0),0);
    ridge(r,mid,int(std::size(mid)),hex(0x2d6466),hex(0x437a78),drift+hover);
    ridge(r,near,int(std::size(near)),hex(0x173f47),hex(0x22545a),drift*2+hover*2);
    // Flattened vanishing board, receding towards the mountain pass.
    const float floor = y + h*0.82f;
    DrawRectangleRec({x,floor,w,h*0.18f},hex(0x102d36));
    for (int row=0; row<3; ++row) {
        const float a = std::pow(1.46f,float(row)), b = a*1.46f;
        const float y1 = floor+(a-1)*h*0.086f, y2 = floor+(b-1)*h*0.086f;
        for (int j=-10; j<11; ++j) {
            if ((row+j)%2 == 0) continue;
            const float ox = x + w*0.49f, step = w*0.074f;
            Vector2 one{ox+j*step*a,y1}, two{one.x+step*a,y1}, three{ox+j*step*b,y2}, four{three.x+step*b,y2};
            face(one,three,two,hex(0x22505a));
            face(three,four,two,hex(0x22505a));
        }
    }
    const float edge = h*(0.93f+0.025f*hover);
    const float kx = x+w*0.705f;
    DrawEllipse(int(kx),int(y+h*0.917f),edge*0.43f,edge*0.044f,fade(BLACK,0.46f));
    knightArt(knight,{kx-edge/2,y+h*0.92f-edge*0.93f,edge,edge});
    star({x+w*0.2f,y+h*0.29f},h*0.056f,fade(gold,0.8f + drift*0.18f));
    endClip();
}

void engravedFrame(Rectangle b) {
    const Theme& t = theme();
    roundRect({b.x-6,b.y-1,b.width+12,b.height+10},8,fade(BLACK, t.id=="wood" ? 0.075f : 0.24f));
    roundRect({b.x-5,b.y-5,b.width+10,b.height+10},7,t.panel);
    roundRectLines({b.x-5,b.y-5,b.width+10,b.height+10},7,1,mix(t.border,t.accent,0.25f));
}
}
