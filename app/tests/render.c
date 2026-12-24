/* renders a scene from a small script on stdin: "set ADR VAL", "note T N V", "run MS", "play", ... -> 32-bit float stereo on stdout */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "engine.h"
#include "plat.h"
int main(void)
{
    char c[32]; int a, b, d, e, usb = 0;
    int32_t lr[512], ub[512];
    eng_init();
    while (scanf("%31s", c) == 1) {
        if (!strcmp(c, "set") && scanf("%i %i", &a, &b) == 2) P.el[a] = (uint8_t)b;
        else if (!strcmp(c, "set2") && scanf("%i %i", &a, &b) == 2) put2(P.el + a, b);
        else if (!strcmp(c, "part") && scanf("%i %i %i", &a, &b, &d) == 3) P.part[a][b] = (uint8_t)d;
        else if (!strcmp(c, "fx") && scanf("%i %i %i", &a, &b, &d) == 3) { P.fx_type = a; P.fx_var = b; P.fx_param = d; }
        else if (!strcmp(c, "dist") && scanf("%i %i %i %i", &a, &b, &d, &e) == 4) { P.drive = a; P.amp = b; P.dlpf = d; P.dlevel = e; }
        else if (!strcmp(c, "eq") && scanf("%i %i", &a, &b) == 2) P.eq[a] = b;
        else if (!strcmp(c, "uni") && scanf("%i %i", &a, &b) == 2) { P.uni = a; P.uni_det = b; }
        else if (!strcmp(c, "bal") && scanf("%i", &a) == 1) P.balance = a;
        else if (!strcmp(c, "bpm") && scanf("%i", &a) == 1) P.bpm10 = a;
        else if (!strcmp(c, "seq") && scanf("%i %i %i %i %i", &a, &b, &d, &e, &(int){0}) >= 4) { }
        else if (!strcmp(c, "note") && scanf("%i %i %i", &a, &b, &d) == 3) eng_note(a, b, d);
        else if (!strcmp(c, "pat")) { char n[200]; FILE *f; if (scanf("%199s", n) != 1 || !(f = fopen(n, "rb")) || fread(&P, sizeof P, 1, f) != 1) return 2; fclose(f); eng_panic(); }   /* a pattern's bytes */
        else if (!strcmp(c, "mute") && scanf("%i", &a) == 1) P.mute = (uint8_t)a;
        else if (!strcmp(c, "scene") && scanf("%i", &a) == 1) scene_apply(&P, a);
        else if (!strcmp(c, "play")) eng_play(1);
        else if (!strcmp(c, "stop")) eng_play(0);
        else if (!strcmp(c, "usb") && scanf("%i", &a) == 1) usb = a;      /* what the cable gets, not the speaker: at a hundredth of this */
        else if (!strcmp(c, "init")) { pat_default(&P); eng_panic(); }
        else if (!strcmp(c, "run") && scanf("%i", &a) == 1) {
            int n = (int)(a * 44.1 / 256 + 0.5);
            while (n--) {
                float f[512]; int i;
                eng_usb = usb ? ub : 0; eng_usb_gain = (float)usb * 0.01f;
                eng_render(lr, 256, 4096);
                for (i = 0; i < 512; i++) f[i] = (usb ? ub : lr)[i] / 8388608.0f;
                fwrite(f, 4, 512, stdout);
            }
            fflush(stdout);
        } else { fprintf(stderr, "? %s\n", c); return 1; }
    }
    return 0;
}
