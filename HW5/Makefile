CC = gcc
CFLAGS = -Wall -Wextra
LIBS = -lpthread

SRCS = pCp.c
OBJS = $(SRCS:.c=.o)
TARGET = pCp

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f $(OBJS) $(TARGET)
