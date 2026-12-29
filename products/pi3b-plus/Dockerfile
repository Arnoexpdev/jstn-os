FROM atlasos-sysroot:003-31
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends mtools systemd fdisk xz-utils && dpkg-query -W > /builder-packages
