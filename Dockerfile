FROM ubuntu:24.04

ARG DEBIAN_FRONTEND=noninteractive

# ── Toolchain + build dependencies ─────────────────────────────────────────
RUN apt-get update && apt-get install -y --no-install-recommends \
    # Build system
    cmake \
    ninja-build \
    make \
    pkg-config \
    # Linux C++20 compilers
    g++-14 \
    clang-18 \
    # ARM bare-metal toolchain (MCU cross-compile + linker map inspection)
    gcc-arm-none-eabi \
    binutils-arm-none-eabi \
    # ARM C++ headers (libstdc++ headers + newlib headers for freestanding C++20)
    libstdc++-arm-none-eabi-dev \
    libnewlib-dev \
    # CAN networking
    can-utils \
    iproute2 \
    # General utilities
    git \
    curl \
    ca-certificates \
    file \
    && rm -rf /var/lib/apt/lists/*

# Set g++-14 / gcc-14 as the default g++ / gcc
RUN update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-14 100 \
    && update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-14 100 \
    && update-alternatives --install /usr/bin/c++ c++ /usr/bin/g++-14 100

# ── Catch2 v3 (Ubuntu 24.04 ships v2 — build from source) ──────────────────
ARG CATCH2_VERSION=v3.7.1
RUN git clone --depth 1 --branch ${CATCH2_VERSION} \
        https://github.com/catchorg/Catch2.git /tmp/catch2 \
    && cmake -S /tmp/catch2 -B /tmp/catch2/build -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCATCH_BUILD_TESTING=OFF \
        -DCATCH_INSTALL_DOCS=OFF \
    && cmake --build /tmp/catch2/build \
    && cmake --install /tmp/catch2/build \
    && rm -rf /tmp/catch2

# ── Verify key tools are present ────────────────────────────────────────────
RUN g++ --version \
    && cmake --version \
    && arm-none-eabi-g++ --version \
    && arm-none-eabi-objdump --version

WORKDIR /workspace
CMD ["/bin/bash"]
