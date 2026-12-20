# Этап 1: сборка
FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake pkg-config nlohmann-json3-dev libcpp-httplib-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY core/ core/
COPY services/signal-api/ services/signal-api/
RUN cmake -S services/signal-api -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j

# Этап 2: исполнение — только бинарник и библиотеки времени выполнения
FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends curl libcpp-httplib0.14t64 \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --system --uid 10001 app
COPY --from=build /src/build/signal-api /usr/local/bin/signal-api
USER app
EXPOSE 8080
HEALTHCHECK --interval=10s --timeout=2s --retries=3 CMD curl -fsS http://127.0.0.1:8080/health || exit 1
CMD ["signal-api"]
