# Multi-stage Dockerfile using Ubuntu LTS
# Builder stage: build the project with cmake
FROM ubuntu:24.04 AS builder
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ca-certificates git && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN cmake -S . -B build && cmake --build build -- -j$(nproc) && cmake --install build --prefix /install

# Runtime stage: minimal Ubuntu image
FROM ubuntu:24.04
# Install only necessary runtime libs
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates libstdc++6 && rm -rf /var/lib/apt/lists/*
# Copy the built executable directly from the builder output and make it executable
COPY --from=builder /src/build/src/http-server /usr/local/bin/http-server
RUN chmod +x /usr/local/bin/http-server
EXPOSE 8080
CMD ["/usr/local/bin/http-server"]
