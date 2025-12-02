CC = gcc
TARGET = 2022310261-w14
SRC = 2022310261_echo.c

CFLAGS = -Wall -Wextra -Werror -std=gnu2x
LDFLAGS = -lpthread

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

.PHONY: clean
clean:
	rm -f $(TARGET) *.o