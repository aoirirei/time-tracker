#!/bin/sh
set -eu
mkdir -p /reports
ctest --test-dir build --output-on-failure --no-tests=error --output-junit /reports/api.xml
gcovr -r . -f 'backend/' --exclude-directories 'build/_deps' \
    --html-details /reports/index.html --xml /reports/coverage.xml --print-summary build
