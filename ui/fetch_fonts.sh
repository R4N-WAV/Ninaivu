#!/usr/bin/env bash
# Print fonts for the rendered face (SIL Open Font License), as TrueType for the renderer (PIL).
# Archivo in the kit's width ladder (Expanded 125, normal 100, Narrow), weights 500-700, and Catamaran 800
# for the Tamil wordmark (wordmarks are free per product, PANEL_TYPOGRAPHY_SPEC section 2).
set -euo pipefail
cd "$(dirname "$0")/fonts"
getttf() {
  local u; u=$(curl -fsS "https://fonts.googleapis.com/css2?family=$1" | grep -o 'https://fonts.gstatic.com[^)]*\.ttf' | head -1)
  curl -fsS -o "$2" "$u"; echo "$2 $(wc -c <"$2") bytes"
}
for w in 500 600 700; do
  getttf "Archivo:wdth,wght@125,$w" ArchivoExpanded-$w.ttf
  getttf "Archivo:wght@$w" Archivo-$w.ttf
  getttf "Archivo+Narrow:wght@$w" ArchivoNarrow-$w.ttf
done
getttf "Catamaran:wght@800" Catamaran-800.ttf
getttf "Anek+Tamil:wdth,wght@125,800" AnekTamilExpanded-800.ttf   # base letterforms of the moulded logo
