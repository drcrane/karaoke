#!/bin/sh
cmake -GNinja -S . -B build
cmake --build build
