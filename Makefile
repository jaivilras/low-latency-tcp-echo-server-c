CC = gcc
CFLAGS = -Wall -O2
SRC = src/server.c
INC = -Iinclude
TARGET = echo_server

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) $(INC) -o $(TARGET)

clean:
	rm -f $(TARGET)
