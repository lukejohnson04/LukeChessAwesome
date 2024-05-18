#!/bin/bash
#Run this in terminal
#+ Command to compile c++ program. here i used common one
# -Wall -Wextra
FLAGS="-std=c++17"
BUILD="RELEASE"

if [ $# -eq 1 ]; then
    BUILD=$1
fi

if [ $BUILD = "debug" ]; then
    FLAGS="$FLAGS -g -fsanitize=undefined"  # Add debug symbols
elif [ $BUILD = "release" ]; then
    FLAGS="$FLAGS -O3 -march=native -s -flto"  # Define NDEBUG macro for release build
elif [ $BUILD = "profile" ]; then
    FLAGS="$FLAGS -O2 -march=native -g -flto"  # Enable profiling
else
    echo "Unknown build type. Available options: debug, release, profile."
    exit 1
fi

DEFINED_FLAG=$(echo $BUILD | tr 'a-z' 'A-Z')
g++ $FLAGS ../Main.cpp -D $DEFINED_FLAG -o chessbot
exit 0