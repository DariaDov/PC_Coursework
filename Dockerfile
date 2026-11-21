FROM ubuntu:24.04
WORKDIR /app
COPY ./build/Coursework .
COPY ./stop_words.txt .
COPY ./index.html .
CMD ["./Coursework"]