#!/usr/bin/env bash

cmake --preset linux-debug &&
cmake --build --preset linux-debug &&
(cd build-debug && ./factory)
