#!/usr/bin/env bash

cmake --preset linux-asan &&
cmake --build --preset linux-asan &&
(cd build-asan && ./factory)
