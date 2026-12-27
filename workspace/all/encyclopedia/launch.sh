#!/bin/sh
pak_dir=$(dirname "$0")
exec "$pak_dir/encyclopedia.elf" "$pak_dir/portraits" > "$LOGS_PATH/Encyclopedia.txt" 2>&1
