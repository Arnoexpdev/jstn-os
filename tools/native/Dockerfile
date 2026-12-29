# Test tools only. No project source or firmware goes into this image.
FROM gcc:15.2.0@sha256:3ae15afe768b06d0c0fe088d822ba5f8045c26630bdacc8d8e7713cf5d8e7289

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
       cmake=3.31.6-2 cmake-data=3.31.6-2 ninja-build=1.12.1-1+b1 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /work
CMD ["cmake", "--version"]
