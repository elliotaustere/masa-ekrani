#!/bin/bash
# Kullanım: derle.sh <arayuz-adresi veya bos> <surum-kodu>
set -e
ADRES="$1"; SURUM="${2:-1}"
BT=/opt/sdk/build-tools/34.0.0; JAR=/opt/sdk/platforms/android-34/android.jar
cd "$(dirname "$0")"; rm -rf build; mkdir -p build/gen build/obj build/src
cp ../index.html assets/index.html
cp -r src/* build/src/
sed -i "s|__ADRES__|$ADRES|" build/src/tr/masa/asistan/AnaEkran.java
sed "s/android:versionCode=\"1\"/android:versionCode=\"$SURUM\"/; s/android:versionName=\"1.0\"/android:versionName=\"1.$SURUM\"/" AndroidManifest.xml > build/AndroidManifest.xml
$BT/aapt2 compile --dir res -o build/res.zip
$BT/aapt2 link -o build/ham.apk -I $JAR --manifest build/AndroidManifest.xml -A assets --java build/gen build/res.zip
javac --release 8 -Xlint:-options -classpath $JAR -d build/obj $(find build/src build/gen -name '*.java') 2>&1 | grep -v "warning\|^Note" || true
(cd build/obj && jar cf ../siniflar.jar .)
java -cp /opt/sdk/r8.jar com.android.tools.r8.D8 --min-api 23 --lib $JAR --output build build/siniflar.jar
cd build && zip -qj ham.apk classes.dex && cd ..
$BT/zipalign -f 4 build/ham.apk build/hizali.apk
$BT/apksigner sign --ks "${IMZA:-imza.jks}" --ks-pass env:IMZA_SIFRE --out build/Masa.apk build/hizali.apk
echo "TAMAM: build/Masa.apk"
