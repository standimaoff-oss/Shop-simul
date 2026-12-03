#!/bin/bash
# shot2.sh <name> <flags...> : снимок 1280x720 в ~/.cache/pv/<name>.jpg и /home/user/pvt/<name>.jpg
n=$1; shift
cd ~/.cache/bl/game
rm -f /tmp/shot_$n.png
timeout 250 xvfb-run -a -s "-screen 0 1280x720x24" ./ShopSim --newgame --nosound --maxtex ${MAXTEX:-128} --shot /tmp/shot_$n.png "$@" > ~/.cache/pv/$n.log 2>&1
echo "rc=$?"; grep -a -E "PERF|SWPOS|SWISS|SWTEST|ERROR|error" ~/.cache/pv/$n.log | head -12
[ -f /tmp/shot_$n.png ] && convert /tmp/shot_$n.png -quality 88 ~/.cache/pv/$n.jpg && cp ~/.cache/pv/$n.jpg /home/user/pvt/$n.jpg && rm /tmp/shot_$n.png && echo "saved $n"
