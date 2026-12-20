FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake pkg-config libssl-dev nlohmann-json3-dev libcpp-httplib-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY core/ core/
COPY security/ security/
COPY services/indicators-api-secure/ services/indicators-api-secure/
RUN cmake -S services/indicators-api-secure -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j --target indicators-api

FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends curl libcpp-httplib0.14t64 \
    && rm -rf /var/lib/apt/lists/* && useradd --system --uid 10001 app
COPY --from=build /src/build/indicators-api /usr/local/bin/indicators-api
USER app
EXPOSE 8080
CMD ["indicators-api"]
