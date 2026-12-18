#!/bin/sh
set -eu

if [ "$#" -lt 2 ]; then
    echo "Usage: $0 <input_file> <symbol_name> [output_file]" >&2
    exit 1
fi

INPUT="$1"
SYMBOL="$2"
OUTPUT="${3:-}"

generate() {
    printf 'static unsigned char %s[] = {\n    ' "$SYMBOL"
    od -An -tx1 -v "$INPUT" | awk '
    BEGIN { ctr = 0 }
    {
        for (i = 1; i <= NF; i++) {
            printf "0x%s,", $i
            if ((ctr % 20) == 19) {
                printf "\n    "
            }
            ctr++
        }
    }
    END {
        printf "0x00\n};\n"
    }'
}

if [ -n "$OUTPUT" ]; then
    mkdir -p "$(dirname "$OUTPUT")"
    generate > "$OUTPUT"
else
    generate
fi
