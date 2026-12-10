#!/bin/sh
set -eu
project_root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
mkdir -p "$project_root/build"
c++ -std=c++17 -Wall -Wextra -Werror -pedantic "$project_root/modules/cpp/main.cpp" -lsqlite3 -o "$project_root/build/autoservice"
