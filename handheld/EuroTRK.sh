#!/bin/bash
cd "$(dirname "$0")/EuroTRK" || exit 1
chmod +x ./EuroTRK-Anbernic-arm64
exec ./EuroTRK-Anbernic-arm64
