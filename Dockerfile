# syntax=docker/dockerfile:1

FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
ARG LLVM_VERSION=23

RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl gpg \
    && curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor -o /usr/share/keyrings/llvm.gpg \
    && echo "deb [signed-by=/usr/share/keyrings/llvm.gpg] https://apt.llvm.org/noble/ llvm-toolchain-noble-${LLVM_VERSION} main" > /etc/apt/sources.list.d/llvm.list
RUN apt-get update && apt-get install -y --no-install-recommends \
    git \
    curl \
    wget \
    ca-certificates \
    procps \
    build-essential \
    python3 \
    python3-dev \
    make \
    cmake \
    ripgrep \
    fd-find \
    pkg-config \
    libglib2.0-dev \
    libfreetype-dev \
    libpng-dev \
    libjpeg-dev \
    libtiff-dev \
    libfontconfig1-dev \
    clang-format-17 \
    clang-${LLVM_VERSION} \
    lld-${LLVM_VERSION} \
    llvm-${LLVM_VERSION} \
    bison \
    flex \
    libx11-dev \
    libxfixes-dev \
    libxi-dev \
    libxrandr-dev \
    libxrender-dev \
    libxinerama-dev \
    libxext-dev \
    libxcb-shape0-dev \
    libxcomposite-dev \
    libxv-dev \
    libxxf86vm-dev \
    libxcursor-dev \
    libxkbcommon-dev \
    libxkbregistry-dev \
    libvulkan-dev \
    libclang-rt-${LLVM_VERSION}-dev \
    libdbus-1-dev \
    libasound2-dev \
    libpulse-dev \
    libjack-dev \
    libsndio-dev \
    libpipewire-0.3-dev \
    libudev-dev \
    libusb-1.0-0-dev \
    libssl-dev \
    libglu1-mesa-dev \
    libgl-dev \
    valgrind \
    libwayland-dev \
    libcurl4-openssl-dev \
    file

RUN rm -rf /var/lib/apt/lists*

RUN mkdir -p /workspace
WORKDIR /workspace

RUN ln -s /usr/lib/x86_64-linux-gnu/glib-2.0 /usr/lib/glib-2.0

RUN update-alternatives --install /usr/bin/clang clang /usr/bin/clang-${LLVM_VERSION} 100 \
        --slave /usr/bin/clang++ clang++ /usr/bin/clang++-${LLVM_VERSION} \
        --slave /usr/bin/clang-cpp clang-cpp /usr/bin/clang-cpp-${LLVM_VERSION} \
    && update-alternatives --install /usr/bin/ld.lld ld.lld /usr/bin/ld.lld-${LLVM_VERSION} 100 \
        --slave /usr/bin/lld lld /usr/bin/lld-${LLVM_VERSION} \
    && update-alternatives --install /usr/bin/llvm-ar llvm-ar /usr/bin/llvm-ar-${LLVM_VERSION} 100 \
        --slave /usr/bin/llvm-ranlib llvm-ranlib /usr/bin/llvm-ranlib-${LLVM_VERSION} \
        --slave /usr/bin/llvm-nm llvm-nm /usr/bin/llvm-nm-${LLVM_VERSION} \
        --slave /usr/bin/llvm-strip llvm-strip /usr/bin/llvm-strip-${LLVM_VERSION}

CMD ["/bin/bash"]

