#!/bin/bash -e

sudo apt-get update

# Ubuntu 26.04 or newer (Qt 6.6 or newer is needed).
sudo apt-get install -y \
    build-essential \
    qt6-base-dev \
    qt6-websockets-dev \
    qt6-webengine-dev \
    qt6-svg-dev \
    qt6-svg-plugins \
    qtkeychain-qt6-dev \
    openconnect

./scripts/install.sh
