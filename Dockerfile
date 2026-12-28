FROM gcc:13

WORKDIR /app

RUN apt-get update && apt-get install -y --no-install-recommends \
    cmake libcpp-httplib-dev libpq-dev pkg-config \
    && rm -rf /var/lib/apt/lists/*

COPY . .

RUN cmake -S . -B build -DCMAKE_CXX_COMPILER=g++ \
    && cmake --build build --parallel 2

CMD ["./build/utanexa_cpp_api"]
