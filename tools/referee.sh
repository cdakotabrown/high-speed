#!/bin/sh
# usage: tools/referee.sh <seeds> <frames> <altered states per sample>   compares the C with the ROM, one process per seed
cd "$(dirname "$0")/.." && make -s build/referee && mkdir -p build/ref && rm -f build/ref/calls* build/ref/map*
seq 1 "$1" | xargs -P "$(($(nproc) > 8 ? 8 : $(nproc)))" -I{} sh -c "build/referee calls {} $2 $3 build/ref/map{} > build/ref/calls{} 2>&1; echo \$? > build/ref/exit{}"
python3 tools/referee_sum.py "$1"
