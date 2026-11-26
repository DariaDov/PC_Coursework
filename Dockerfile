FROM gcc:14
WORKDIR /app
COPY . .
RUN wget https://github.com/simdjson/simdjson/blob/master/singleheader/simdjson.h
RUN wget https://github.com/simdjson/simdjson/blob/master/singleheader/simdjson.cpp
RUN c++ --std=c++20 -O2 ./server.cpp ./simdjson.cpp -lssl -lcrypto -o server
CMD ["./server"]