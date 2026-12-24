#!/bin/sh
cd "$(dirname "$0")/.." && gcc -O2 -march=native -Wall -Wno-unused-function -Wno-misleading-indentation -DPLAT_HOST -I${FM1B:-../base}/include -Idsp tests/render.c dsp/engine.c -lm -o /tmp/render
