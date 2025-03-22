CC = gcc
CFLAGS = -Wall -Wextra
OBJ_FILES = part2.o part3.o appendMeMore.o

all: program

program: $(OBJ_FILES)
	$(CC) $(CFLAGS) -o $@ $^

part2.o: part2.c
	$(CC) $(CFLAGS) -c $<

part3.o: part3.c
	$(CC) $(CFLAGS) -c $<

appendMeMore.o: appendMeMore.c
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f program $(OBJ_FILES)