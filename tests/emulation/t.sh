H=$(cd "$(dirname "$0")" && pwd); v=$1; sc=$2; d=${WORK:-/tmp/mahjong-test}/t_${v}_$sc; [ -n "$KEEP" ] || { rm -rf $d; mkdir -p $d/out; cp -r ${GAMES:-.}/MahjongDeluxe_${v}_GCC $d/g; }
cd $d/g; timeout 100 python3 $H/run.py $d/out $sc -C 68030 -H disable -m ${MEM:-16384} -s 8 -V progdir:$d/g *.exe > $d/log 2>&1; echo "rc $?" >> $d/log; echo "=== $v $sc"; tail -${N:-22} $d/log | cut -c1-230
