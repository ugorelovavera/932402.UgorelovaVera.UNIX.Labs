CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=c11
TARGET  = server
SRC     = server.c
PORT    = 8080

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

test: $(TARGET)
	./test.sh $(PORT)

clean:
	rm -f $(TARGET) server.log

.PHONY: all test clean