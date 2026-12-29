FROM debian@sha256:8fc23199a66929a35c183c2592c022cd5a99f07fd512fc0e1b9cee4b7329fe2c
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends build-essential cmake ninja-build python3 python3-pil libsdl2-dev xvfb xauth xdotool x11-utils && dpkg-query -W >/opt/packages
