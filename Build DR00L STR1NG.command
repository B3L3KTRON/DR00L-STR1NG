#!/bin/bash
# ============================================================================
#  DR00L STR1NG – Mac-Builder
#  Doppelklick im Finder genügt. Baut AU + VST3 + Standalone-App,
#  installiert die Plugins und startet die App.
#
#  Braucht KEINE Xcode-App – nur die kostenlosen Command Line Tools
#  (werden bei Bedarf angeboten). CMake holt sich der Builder selbst.
#
#  Optionen (im Terminal):  --universal   Universal Binary (Apple Silicon + Intel)
#                           --clean       vorher alles neu bauen
# ============================================================================

set -uo pipefail
cd "$(dirname "$0")" || exit 1
ROOT="$PWD"

LIME=$'\e[38;2;200;255;61m'; CYAN=$'\e[38;2;61;224;255m'; RED=$'\e[38;2;255;90;61m'
DIM=$'\e[2m'; BOLD=$'\e[1m'; R=$'\e[0m'

BUILD="$ROOT/build-mac"
LOG="$BUILD/builder.log"
mkdir -p "$BUILD"
: > "$LOG"

step() { echo "${LIME}●${R} $*"; }
ok()   { echo "  ${CYAN}✓${R} $*"; }
note() { echo "  ${DIM}$*${R}"; }
die()  {
    echo
    echo "${RED}✕ $*${R}"
    echo "${DIM}  Protokoll: $LOG${R}"
    echo
    read -n1 -rsp "Taste drücken zum Schließen …"
    exit 1
}

# Lange Befehle mit Tropfen-Spinner und Zeit, Ausgabe ins Protokoll
run() {
    local label="$1"; shift
    "$@" >>"$LOG" 2>&1 &
    local pid=$! t0=$SECONDS frames=("·  " "•  " "●  " " ●." "  ●" "  ·")
    local i=0
    while kill -0 "$pid" 2>/dev/null; do
        printf "\r  ${CYAN}%s${R} %s ${DIM}%ds${R}   " "${frames[i % 6]}" "$label" $((SECONDS - t0))
        i=$((i + 1)); sleep 0.25
    done
    wait "$pid"; local rc=$?
    printf "\r\033[K"
    return $rc
}

clear
echo
echo "  ${BOLD}DR${LIME}00${R}${BOLD}L STR1NG${R}  ${DIM}// Mac-Builder${R}"
echo "  ${LIME}  ' '${R}"
echo

ARCH="$(uname -m)"
CLEAN=0
for a in "$@"; do
    case "$a" in
        --universal) ARCH="arm64;x86_64" ;;
        --clean)     CLEAN=1 ;;
    esac
done

# --- 1. Compiler: Command Line Tools ---------------------------------------------
step "Compiler prüfen"
if ! xcode-select -p >/dev/null 2>&1 || ! xcrun --find clang++ >/dev/null 2>&1; then
    note "Die Command Line Tools fehlen. macOS öffnet gleich ein Installationsfenster."
    xcode-select --install >/dev/null 2>&1
    die "Bitte die Installation im Fenster abschließen (ca. 5–10 Min.) und den Builder danach erneut starten."
fi
ok "$(xcrun clang++ --version | head -1)"

# --- 2. CMake (vorhanden → CMake.app → Homebrew → eigene Kopie) -----------------
step "CMake prüfen"
CMAKE=""
if command -v cmake >/dev/null 2>&1; then
    CMAKE="$(command -v cmake)"
elif [ -x "/Applications/CMake.app/Contents/bin/cmake" ]; then
    CMAKE="/Applications/CMake.app/Contents/bin/cmake"
elif [ -x "/opt/homebrew/bin/cmake" ]; then
    CMAKE="/opt/homebrew/bin/cmake"
elif [ -x "$BUILD/.tools/bin/cmake" ]; then
    CMAKE="$BUILD/.tools/bin/cmake"
else
    note "Keine CMake-Installation gefunden – lade eine private Kopie in den Build-Ordner."
    run "lade CMake" /usr/bin/python3 -m venv "$BUILD/.tools" || die "Konnte keine Python-Umgebung anlegen."
    run "lade CMake" "$BUILD/.tools/bin/pip" install --quiet --upgrade pip cmake ninja || die "CMake-Download fehlgeschlagen (Internet?)."
    CMAKE="$BUILD/.tools/bin/cmake"
fi
ok "$("$CMAKE" --version | head -1)"

GENERATOR="Unix Makefiles"
if [ -x "$BUILD/.tools/bin/ninja" ]; then
    GENERATOR="Ninja"; export PATH="$BUILD/.tools/bin:$PATH"
elif command -v ninja >/dev/null 2>&1; then
    GENERATOR="Ninja"
fi

# --- 3. Neuesten Stand holen (falls per Git/GitHub Desktop geklont) ---------------
if [ -d "$ROOT/.git" ]; then
    step "Neuesten Stand holen"
    if git -C "$ROOT" pull --ff-only >>"$LOG" 2>&1; then
        ok "$(git -C "$ROOT" log --oneline -1)"
    else
        note "Kein Update möglich (offline oder lokale Änderungen) – baue den vorhandenen Stand."
    fi
fi

# --- 4. Konfigurieren + Bauen ----------------------------------------------------
[ "$CLEAN" = 1 ] && rm -rf "$BUILD/cmake"
CPUS="$(sysctl -n hw.ncpu 2>/dev/null || echo 8)"

step "Konfigurieren ${DIM}($ARCH, $GENERATOR)${R}"
run "konfiguriere (beim ersten Mal wird JUCE geladen)" \
    "$CMAKE" -S "$ROOT" -B "$BUILD/cmake" -G "$GENERATOR" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_OSX_ARCHITECTURES="$ARCH" \
    || die "Konfiguration fehlgeschlagen. Häufigster Grund: keine Internetverbindung für den JUCE-Download."
ok "bereit"

step "Bauen ${DIM}(erstes Mal 3–6 Min., danach Sekunden)${R}"
run "baue AU + VST3 + App" \
    "$CMAKE" --build "$BUILD/cmake" --config Release --target DR00LSTR1NG_All --parallel "$CPUS" \
    || die "Build fehlgeschlagen. Schick mir die letzten Zeilen aus dem Protokoll."
ok "fertig gebaut"

# --- 5. Installieren -------------------------------------------------------------
ART="$BUILD/cmake/DR00LSTR1NG_artefacts/Release"
APP_SRC="$ART/Standalone/DR00L STR1NG.app"
COMP="$HOME/Library/Audio/Plug-Ins/Components/DR00L STR1NG.component"
VST3="$HOME/Library/Audio/Plug-Ins/VST3/DR00L STR1NG.vst3"
APP="$HOME/Applications/DR00L STR1NG.app"

step "Installieren"
mkdir -p "$(dirname "$COMP")" "$(dirname "$VST3")" "$HOME/Applications"
rm -rf "$COMP" "$VST3" "$APP"
ditto "$ART/AU/DR00L STR1NG.component" "$COMP"   || die "AU konnte nicht installiert werden."
ditto "$ART/VST3/DR00L STR1NG.vst3"     "$VST3"   || die "VST3 konnte nicht installiert werden."
ditto "$APP_SRC"                        "$APP"    || die "App konnte nicht installiert werden."
# lokal gebaut: ad-hoc signieren, damit macOS die Plugins ohne Rückfrage lädt
codesign --force --deep -s - "$COMP" "$VST3" "$APP" >>"$LOG" 2>&1
ok "AU   → ~/Library/Audio/Plug-Ins/Components"
ok "VST3 → ~/Library/Audio/Plug-Ins/VST3"
ok "App  → ~/Applications"

# --- 6. AU bei macOS anmelden + prüfen -------------------------------------------
step "Audio Unit prüfen (auval)"
killall -9 AudioComponentRegistrar >/dev/null 2>&1
if run "auval" auval -v aumu Dr0l B3LK; then
    ok "AU validiert – Logic & Co. finden es unter B3L3KTRON"
else
    note "auval meldet ein Problem (Details im Protokoll). Die App und VST3 funktionieren trotzdem."
fi

echo
echo "  ${LIME}●${R} ${BOLD}Fertig.${R} DR00L STR1NG startet jetzt."
echo "  ${DIM}Nächstes Mal: einfach wieder doppelklicken – holt Updates und baut nur Geändertes.${R}"
echo
open "$APP"
read -n1 -rsp "Taste drücken zum Schließen …"
echo
