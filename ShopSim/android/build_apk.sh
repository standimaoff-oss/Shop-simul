#!/bin/bash
# ShopSim -> APK для Android. Java-кода нет: игра - это libshopsim.so, её запускает системная NativeActivity.
#
# Нужно (пути можно задать переменными окружения):
#   ANDROID_NDK   - Android NDK r26+            (https://dl.google.com/android/repository/android-ndk-r26d-linux.zip)
#   BUILD_TOOLS   - папка build-tools/34.0.0    (https://dl.google.com/android/repository/build-tools_r34-linux.zip)
#   ANDROID_JAR   - platforms/android-34/android.jar (https://dl.google.com/android/repository/platform-34-ext7_r03.zip)
#   JAVA_HOME     - JDK 17 или новее (нужен apksigner и keytool)
#   cmake, make, python3 + Pillow
#
# Запуск:  android/build_apk.sh [папка_сборки] [итоговый.apk]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
A="$ROOT/android"
OUT="${1:-$ROOT/build/android}"
APK="${2:-$OUT/ShopSim.apk}"
: "${ANDROID_NDK:=$HOME/.cache/android/android-ndk-r26d}"
: "${BUILD_TOOLS:=$HOME/.cache/android/sdk/build-tools/34.0.0}"
: "${ANDROID_JAR:=$HOME/.cache/android/sdk/platforms/android-34/android.jar}"
: "${JAVA_HOME:=/usr/lib/jvm/java-21-openjdk-amd64}"
: "${ABIS:=arm64-v8a armeabi-v7a}"          # 64-битные телефоны и старые 32-битные
: "${MIN_API:=21}"
: "${JOBS:=2}"
export JAVA_HOME PATH="$JAVA_HOME/bin:$PATH"

for f in "$ANDROID_NDK/build/cmake/android.toolchain.cmake" "$BUILD_TOOLS/aapt" "$BUILD_TOOLS/zipalign" "$BUILD_TOOLS/apksigner" "$ANDROID_JAR"; do
  [ -e "$f" ] || { echo "нет файла: $f"; exit 1; }
done

STAGE="$OUT/stage"
rm -rf "$STAGE"; mkdir -p "$STAGE/lib" "$STAGE/assets"

# ---- 1. библиотека игры под каждую архитектуру
for abi in $ABIS; do
  echo "== сборка $abi"
  cmake -S "$ROOT" -B "$OUT/$abi" -G "Unix Makefiles" \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM="android-$MIN_API" -DANDROID_STL=c++_static \
    -DCMAKE_BUILD_TYPE=Release > "$OUT/cmake-$abi.log"
  make -C "$OUT/$abi" -j"$JOBS" ShopSim 2>&1 | tee "$OUT/make-$abi.log" | grep -E "error|warning: unused|Built target|\*\*\*" || true
  SO="$(find "$OUT/$abi" -name libshopsim.so | head -1)"
  [ -n "$SO" ] || { echo "libshopsim.so для $abi не собралась, см. $OUT/make-$abi.log"; exit 1; }
  mkdir -p "$STAGE/lib/$abi"
  "$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" --strip-unneeded -o "$STAGE/lib/$abi/libshopsim.so" "$SO"
done

# ---- 2. ресурсы игры: корень папки assets внутри APK = папка assets проекта
#         крупные картинки уменьшаются (см. ниже APK_MAXTEX): памяти и места нужно в несколько раз меньше
cp -r "$ROOT/assets/." "$STAGE/assets/"
mkdir -p "$STAGE/assets/licenses"                 # тексты лицензий едут вместе с игрой
cp "$ROOT/LICENSES.md" "$STAGE/assets/licenses/LICENSES.md"
cp "$ROOT/third_party/raylib/LICENSE" "$STAGE/assets/licenses/raylib-LICENSE.txt"
cp "$ROOT/third_party/earcut/LICENSE" "$STAGE/assets/licenses/earcut-LICENSE.txt"
cp "$ROOT"/third_party/quaternius/License-*.txt "$STAGE/assets/licenses/"
# шаг 5.71: Чунцин в APK не кладётся (APK_CQ=1 - положить). С телефона в него всё равно не попасть (вход только через отладочное
#           меню F3), а его файлы - около 10 МБ в APK и лишняя память при запуске. Без chongqing.txt игра этот город просто не строит.
if [ "${APK_CQ:-0}" != 1 ]; then
  rm -f "$STAGE/assets/chongqing.txt" "$STAGE/assets/cq_floor.bin" "$STAGE/assets/models"/cq_*
fi
# шаг 5.71: предел размера картинок APK_MAXTEX (по умолчанию 512; раньше 1024 и только в папке textures). Причина - место:
#           APK и архив для Windows должны вместе с исходниками помещаться в рабочую папку. В архиве для Windows картинки прежние.
python3 - "${APK_MAXTEX:-512}" "$STAGE/assets/textures" "$STAGE/assets/models" <<'PY'
import os, sys
from PIL import Image
LIM = int(sys.argv[1])
n = 0
for d in sys.argv[2:]:
  for name in sorted(os.listdir(d)):
    p = os.path.join(d, name)
    if not name.lower().endswith((".jpg", ".png")):
        continue
    if name == "swiss_height.png":      # шаг 5.52: это не картинка, а карта высот в особой записи - уменьшать нельзя
        continue
    try:
        im = Image.open(p)
    except Exception:
        continue
    m = max(im.size)
    if m <= LIM:
        continue
    k = float(LIM) / m
    size = (max(1, round(im.size[0] * k)), max(1, round(im.size[1] * k)))
    im = im.resize(size, Image.LANCZOS)
    if name.lower().endswith(".jpg"):
        im.convert("RGB").save(p, quality=84, optimize=True)      # шаг 5.62: было 90
    else:
        im.save(p, optimize=True)
    n += 1
print("уменьшено текстур:", n)
PY

# шаг 5.62: модели - в плотную запись (без потерь; уже упакованные пропускаются)
python3 "$ROOT/tools/pack_ssm.py" "$STAGE/assets/models"

# ---- 3. упаковка
UNSIGNED="$OUT/unsigned.apk"; ALIGNED="$OUT/aligned.apk"
rm -f "$UNSIGNED" "$ALIGNED" "$APK"
"$BUILD_TOOLS/aapt" package -f -M "$A/AndroidManifest.xml" -S "$A/res" -A "$STAGE/assets" -I "$ANDROID_JAR" -F "$UNSIGNED"
( cd "$STAGE" && zip -q -r -9 "$UNSIGNED" lib )
# шаг 5.62: плотная упаковка. aapt сжимает слабо; 7z тем же методом (deflate) сжимает те же файлы плотнее; на всём APK это 1,4 % (замер шага 5.64: 54 715 430 -> 53 931 740 байт).
# Что лежало без сжатия (картинки, звук, resources.arsc), так и остаётся без сжатия. REPACK=0 - пропустить.
if [ "${REPACK:-1}" = 1 ] && command -v 7z >/dev/null; then
  RP="$OUT/repack"; rm -rf "$RP"; mkdir -p "$RP/x"
  python3 - "$UNSIGNED" "$RP" <<'PY'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
st = [i.filename for i in z.infolist() if i.compress_type == zipfile.ZIP_STORED and not i.is_dir()]
df = [i.filename for i in z.infolist() if i.compress_type != zipfile.ZIP_STORED and not i.is_dir()]
z.extractall(sys.argv[2] + "/x")
open(sys.argv[2] + "/stored.lst", "w", encoding="utf-8").write("\n".join(st) + "\n")
open(sys.argv[2] + "/deflated.lst", "w", encoding="utf-8").write("\n".join(df) + "\n")
print("упаковка заново: без сжатия %d файлов, сжатых %d" % (len(st), len(df)))
PY
  ( cd "$RP/x" && 7z a -tzip -mx=0 -bso0 -bsp0 "$RP/new.apk" @"$RP/stored.lst" \
      && 7z a -tzip -mx=9 -mfb=258 -mpass=10 -mmt="$JOBS" -bso0 -bsp0 "$RP/new.apk" @"$RP/deflated.lst" )
  N0=$(unzip -Z1 "$UNSIGNED" | grep -v '/$' | wc -l); N1=$(unzip -Z1 "$RP/new.apk" | wc -l)
  if [ "$N0" = "$N1" ] && unzip -tq "$RP/new.apk" >/dev/null; then
    echo "было $(stat -c %s "$UNSIGNED") байт, стало $(stat -c %s "$RP/new.apk") байт"; mv "$RP/new.apk" "$UNSIGNED"
  else echo "упаковка заново не удалась ($N0 / $N1 файлов): оставлен обычный архив"; fi
  rm -rf "$RP"
fi
"$BUILD_TOOLS/zipalign" -f 4 "$UNSIGNED" "$ALIGNED"

# ---- 4. подпись. Ключ лежит в проекте, чтобы новые версии ставились поверх старых без удаления игры
KS="$A/shopsim-debug.keystore"
if [ ! -f "$KS" ]; then
  keytool -genkeypair -keystore "$KS" -storepass shopsim -keypass shopsim -alias shopsim \
    -keyalg RSA -keysize 2048 -validity 10950 -dname "CN=ShopSim, O=ShopSim, C=RU" 2>/dev/null
fi
"$BUILD_TOOLS/apksigner" sign --ks "$KS" --ks-pass pass:shopsim --key-pass pass:shopsim --ks-key-alias shopsim \
  --min-sdk-version "$MIN_API" --out "$APK" "$ALIGNED"
rm -f "$UNSIGNED" "$ALIGNED" "$APK.idsig"
"$BUILD_TOOLS/apksigner" verify --min-sdk-version "$MIN_API" "$APK" && echo "подпись в порядке"
ls -l "$APK"
