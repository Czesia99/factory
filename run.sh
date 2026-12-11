#!/usr/bin/env bash

cmake --preset linux-release &&
cmake --build --preset linux-release &&
(cd build-release && ./factory)
