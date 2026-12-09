FROM gcc:13

WORKDIR /app

COPY . .

RUN g++ -std=c++17 -O2 src/main.cpp -o utanexa_cpp_api

CMD ["./utanexa_cpp_api"]
