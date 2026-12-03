#!/bin/bash
# Ставит всё, что нужно для сборки под Linux, Windows и Android в чистой песочнице. Запуск: bash tools/setup_env.sh
set -x
sudo -n apt-get update -qq
sudo -n apt-get install -y --no-install-recommends p7zip-full cmake make g++ pkg-config libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libgl1-mesa-dev libgl1-mesa-dri xvfb xauth xdotool mingw-w64 wine openjdk-21-jdk-headless unzip zip curl imagemagick glslang-tools
pip install -q shapely numpy pillow
A=$HOME/.cache/android; mkdir -p $A/sdk/build-tools $A/sdk/platforms; cd $A
U=https://dl.google.com/android/repository
[ -d sdk/build-tools/34.0.0 ] || { curl -sLO $U/build-tools_r34-linux.zip && unzip -q build-tools_r34-linux.zip && mv android-14 sdk/build-tools/34.0.0; }
[ -d sdk/platforms/android-34 ] || { curl -sLO $U/platform-34-ext7_r03.zip && unzip -q platform-34-ext7_r03.zip -d pl && mv pl/* sdk/platforms/android-34; }
[ -d android-ndk-r26d ] || { curl -sLO $U/android-ndk-r26d-linux.zip && unzip -q android-ndk-r26d-linux.zip; }
ls sdk/build-tools/34.0.0 | head -3; ls sdk/platforms/android-34 | head -3; ls android-ndk-r26d | head -3
echo SETUP_DONE

# шаг 5.71: Blender и шрифты для зданий Чунцина; файл подкачки - в песочнице 2 ГБ памяти, а игра без --maxtex занимает около 2,4 ГБ
# (без подкачки запуск под Wine и снимки в полном качестве обрывались: «Killed»)
sudo -n apt-get install -y --no-install-recommends blender fonts-noto-cjk || true
if [ ! -f /swapfile ]; then sudo -n dd if=/dev/zero of=/swapfile bs=1M count=3072 status=none && sudo -n chmod 600 /swapfile && sudo -n mkswap /swapfile >/dev/null && sudo -n swapon /swapfile || true; fi
