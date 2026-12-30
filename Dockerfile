FROM gcc:13

WORKDIR /app

RUN apt-get update && apt-get install -y --no-install-recommends \
    cmake libcpp-httplib-dev libpq-dev libmaxminddb-dev pkg-config curl \
    && rm -rf /var/lib/apt/lists/*

# Free city database (CC BY 4.0, https://db-ip.com), refreshed on every image build.
# Falls back to last month's file if this month's is not published yet.
RUN set -e; \
    for month in "$(date +%Y-%m)" "$(date -d "$(date +%Y-%m-15) -1 month" +%Y-%m)"; do \
      if curl -fsSL -o geoip.mmdb.gz "https://download.db-ip.com/free/dbip-city-lite-$month.mmdb.gz"; then break; fi; \
    done; \
    gunzip geoip.mmdb.gz
ENV GEOIP_DB_PATH=/app/geoip.mmdb

COPY . .

RUN cmake -S . -B build -DCMAKE_CXX_COMPILER=g++ \
    && cmake --build build --parallel 2

CMD ["./build/utanexa_cpp_api"]
