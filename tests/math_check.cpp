// Prints SDR output for reference HLG inputs. Build: cl /EHsc /O2 /I..\src math_check.cpp
#include "HdrToSdrMath.h"
#include <cstdio>
int main() {
    hdr2sdr::Settings s;
    for (int tm = 1; tm <= 2; ++tm) {
        s.tonemap = tm;
        auto p = hdr2sdr::prepare(s);
        printf("tonemap=%s\n", tm == 1 ? "BT.2446A" : "clip");
        const double greys[] = {0.0, 0.1, 0.25, 0.5, 0.6, 0.75, 0.85, 0.95, 1.0};
        for (double v : greys) {
            double in[3] = {v, v, v}, out[3];
            hdr2sdr::process(p, in, out);
            printf("  HLG %.2f -> %.4f %.4f %.4f\n", v, out[0], out[1], out[2]);
        }
        const double cols[][3] = {{0.75,0.2,0.2},{0.2,0.75,0.2},{0.2,0.2,0.75},{0.7,0.55,0.45}};
        for (auto &c : cols) {
            double out[3]; hdr2sdr::process(p, c, out);
            printf("  HLG (%.2f %.2f %.2f) -> %.4f %.4f %.4f\n", c[0],c[1],c[2], out[0], out[1], out[2]);
        }
    }
}
