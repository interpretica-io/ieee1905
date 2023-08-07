#!/bin/bash
set -e
echo "compile warns stage"

pwd

cd src/
CFLAGS="-DHAS_UBUS -DEXTENSION_ALLOWED" make
