#!/bin/sh
# Builds the browser version into docs/index.html (one self-contained file,
# served by GitHub Pages).
# Needs Emscripten: https://emscripten.org/docs/getting_started/downloads.html
cd "$(dirname "$0")/.."
em++ main.cpp -o docs/index.html -O2 -I . \
  -sLEGACY_GL_EMULATION -sGL_UNSAFE_OPTS=0 -lglut -lGL \
  -sALLOW_MEMORY_GROWTH -sENVIRONMENT=web -sSINGLE_FILE \
  --shell-file web/shell.html
# Emscripten minifies the doctype to "<!doctypehtml>"; write it out normally
sed -i '1s/^<!doctypehtml>/<!DOCTYPE html>/' docs/index.html
