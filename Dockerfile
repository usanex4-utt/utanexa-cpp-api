FROM gcc:13

WORKDIR /app

RUN apt-get update && apt-get install -y --no-install-recommends \
    libcpp-httplib-dev pkg-config libpq-dev \
    && rm -rf /var/lib/apt/lists/*

COPY . .

RUN g++ -std=c++17 -O2 src/main.cpp -o utanexa_cpp_api \
    $(pkg-config --cflags --libs cpp-httplib libpq)

CMD ["./utanexa_cpp_api"]
