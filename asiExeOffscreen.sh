#!/bin/bash

export DISPLAY=:99.0
which Xvfb
Xvfb :99 -screen 0 1024x768x24 > /dev/null 2>&1 &
sleep 3

EXEC_PATH=$(dirname "$0")
export LD_LIBRARY_PATH="${EXEC_PATH}/:${EXEC_PATH}/asi-plugins"
eval "${EXEC_PATH}/asiExe $@"
