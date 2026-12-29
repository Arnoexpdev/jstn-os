ARG BASE=debian@sha256:8fc23199a66929a35c183c2592c022cd5a99f07fd512fc0e1b9cee4b7329fe2c
ARG SYSROOT_PLATFORM=linux/arm64
FROM --platform=${SYSROOT_PLATFORM} ${BASE} AS target
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    libsdl2-dev=2.26.5+dfsg-1 libstdc++-12-dev libc6-dev && \
    dpkg-query -W >/target-packages

FROM ${BASE}
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++-12-aarch64-linux-gnu binutils-aarch64-linux-gnu cmake ninja-build python3 file && \
    dpkg-query -W >/opt/build-packages
COPY --from=target /target-packages /opt/target-packages
COPY --from=target /usr/include/ /opt/arm64/usr/include/
COPY --from=target /usr/lib/aarch64-linux-gnu/ /opt/arm64/usr/lib/aarch64-linux-gnu/
COPY --from=target /usr/bin/sdl2-config /opt/arm64/usr/bin/sdl2-config
RUN ln -s usr/lib /opt/arm64/lib && \
    cd /opt/arm64 && find usr -type f -print0 | sort -z | xargs -0 sha256sum >/opt/sysroot-files
