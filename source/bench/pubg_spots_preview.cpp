// Preview of the PUBG map overlay (pubg_map.h MapOverlay::render, the app's own drawing) over the official Erangel map:
// writes a BMP so the good-spot marks can be checked for size and clutter without the game.
//   preview.exe <Erangel.u8 4096x4096 gray> <Erangel.txt> <out.bmp> <screen height> <map px on screen> <spots 0/1> <all 0/1>
#include <windows.h>
#include <string>
#define PUBGMAP_NO_CAPTURE
#include "../mapfit.h"
#include "../pubg_map.h"
#include <cstdio>
int main(int argc, char** argv) {
    if (argc < 8) return 2;
    std::vector<unsigned char> gray(4096u * 4096);
    FILE* f = fopen(argv[1], "rb"); if (!f || fread(gray.data(), 1, gray.size(), f) != gray.size()) return 3; fclose(f);
    std::wstring labelsPath; for (const char* p = argv[2]; *p; ++p) labelsPath += (wchar_t)(unsigned char)*p;
    auto labels = pubgmap::readLabels(labelsPath);
    int h = atoi(argv[4]), w = h * 16 / 9; double S = atof(argv[5]); bool spots = atoi(argv[6]), all = atoi(argv[7]);
    double ox = (w - S) / 2, oy = (h - S) / 2;
    std::vector<pubgmap::Label> kept;
    for (auto& l : labels) { if (l.kind >= 5 ? spots : all) kept.push_back(l); }
    MapOverlay o; o.render(w, h, kept, ox, oy, S, 1, 1, L"Erangel");
    std::vector<unsigned char> out(size_t(w) * h * 3);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        double u = (x - ox) / S, v = (y - oy) / S; int g = 30;
        if (u >= 0 && u < 1 && v >= 0 && v < 1) g = gray[size_t(int(v * 4096)) * 4096 + int(u * 4096)];
        const unsigned char* p = &o.pixels[(size_t(y) * w + x) * 4]; unsigned a = p[3];
        unsigned char* q = &out[(size_t(h - 1 - y) * w + x) * 3];
        for (int c = 0; c < 3; c++) q[c] = (unsigned char)std::min(255u, p[c] + g * (255 - a) / 255);
    }
    FILE* b = fopen(argv[3], "wb"); if (!b) return 4;
    BITMAPFILEHEADER fh = {0x4D42, DWORD(54 + out.size()), 0, 0, 54}; BITMAPINFOHEADER ih = {40, w, h, 1, 24, 0, DWORD(out.size()), 0, 0, 0, 0};
    fwrite(&fh, sizeof fh, 1, b); fwrite(&ih, sizeof ih, 1, b); fwrite(out.data(), 1, out.size(), b); fclose(b);
    return 0;
}
