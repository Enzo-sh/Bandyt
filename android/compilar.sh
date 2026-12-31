#!/usr/bin/env bash
# Arma el APK sin Android Studio. Necesita aapt, apksigner, zipalign, dalvik-exchange y proguard-cli (Ubuntu/Pop!_OS),
# KOTLINC (carpeta de kotlinc 1.9) y ANDROID_JAR (android.jar de la API 34).
set -euo pipefail
cd "$(dirname "$0")"
: "${KOTLINC:?Falta KOTLINC}" "${ANDROID_JAR:?Falta ANDROID_JAR}"
SRC=app/src/main; OBRA=$(mktemp -d); trap 'rm -rf -- "${OBRA:?}"' EXIT
mkdir -p "$OBRA"/{gen,clases,dex} salida
aapt package -f -m -J "$OBRA/gen" -M $SRC/AndroidManifest.xml -S $SRC/res -A $SRC/assets -I "$ANDROID_JAR" -F "$OBRA/base.apk"
javac -nowarn --release 8 -d "$OBRA/clases" "$OBRA"/gen/app/bandyt/movil/R.java 2>/dev/null
"$KOTLINC/bin/kotlinc" -nowarn -no-jdk -no-reflect -jvm-target 1.8 -Xlambdas=class -Xsam-conversions=class -Xstring-concat=inline \
    -Xno-call-assertions -Xno-param-assertions -classpath "$ANDROID_JAR:$OBRA/clases" -d "$OBRA/clases" $SRC/kotlin
(cd "$OBRA/clases" && jar cf ../clases.jar app)
proguard -injars "$OBRA/clases.jar" -injars "$KOTLINC/lib/kotlin-stdlib.jar(!META-INF/**,!**.kotlin_builtins,!**.kotlin_metadata)" \
    -libraryjars "$ANDROID_JAR" -outjars "$OBRA/chico.jar" @reglas.pro
dalvik-exchange --dex --min-sdk-version=26 --output="$OBRA/dex/classes.dex" "$OBRA/chico.jar"
cp "$OBRA/base.apk" "$OBRA/app.apk"
(cd "$OBRA/dex" && zip -q ../app.apk classes.dex)
zipalign -f 4 "$OBRA/app.apk" "$OBRA/alineado.apk"
if [ ! -f firma/bandyt.keystore ]; then
    mkdir -p firma; (umask 077; head -c 24 /dev/urandom | base64 | tr -d '/+=' > firma/clave.txt)
    keytool -genkeypair -keystore firma/bandyt.keystore -alias bandyt -keyalg RSA -keysize 3072 -validity 12000 -storepass:file firma/clave.txt -keypass:file firma/clave.txt -dname "CN=Bandyt" 2>/dev/null
fi
apksigner sign --ks firma/bandyt.keystore --ks-key-alias bandyt --ks-pass file:firma/clave.txt --min-sdk-version 26 --out salida/Bandyt-android.apk "$OBRA/alineado.apk"
rm -f salida/*.idsig
apksigner verify --min-sdk-version 26 --verbose salida/Bandyt-android.apk | head -4
ls -l salida/Bandyt-android.apk
