CC = gcc
CFLAGS = -Wall -Wextra -pedantic
LDFLAGS = -lpthread

all: BibakBOXServer BibakBOXClient

BibakBOXServer: BibakBOXServer.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

BibakBOXClient: BibakBOXClient.o
	$(CC) $(CFLAGS) $^ -o $@

BibakBOXServer.o: BibakBOXServer.c
	$(CC) $(CFLAGS) -c $< -o $@

BibakBOXClient.o: BibakBOXClient.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f BibakBOXServer BibakBOXClient *.o
