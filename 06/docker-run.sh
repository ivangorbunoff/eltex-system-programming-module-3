#!/bin/sh

make && exec docker run --rm -it -v "$PWD:/app:ro" -w /app ubuntu:24.04 ./udp_chat "$1"
