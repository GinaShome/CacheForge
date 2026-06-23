CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -O2 -pthread

SRC := src/main.cpp src/server.cpp src/kv_store.cpp src/command_parser.cpp src/persistence.cpp
SERVER_BIN := mini_redis
BENCH_BIN := kv_bench

.PHONY: all clean run benchmark

all: $(SERVER_BIN) $(BENCH_BIN)

$(SERVER_BIN): $(SRC)
	$(CXX) $(CXXFLAGS) -o $@ $(SRC)

$(BENCH_BIN): tools/benchmark.cpp
	$(CXX) $(CXXFLAGS) -o $@ tools/benchmark.cpp

run: $(SERVER_BIN)
	./$(SERVER_BIN) 6379 mini_redis.aof

benchmark: $(BENCH_BIN)
	./$(BENCH_BIN) 6379 8 1000

clean:
	rm -f $(SERVER_BIN) $(BENCH_BIN) *.aof
