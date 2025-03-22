target: myqueue biboClient biboServer

biboClient:biboClient.c 
	gcc biboClient.c -o biboClient -Wall -lrt -lpthread
biboServer:biboServer.c
	gcc myqueue.o biboServer.c -o biboServer -Wall -lrt -lpthread
myqueue:myqueue.c
	gcc myqueue.c -c -Wall
clean:
	rm biboClient biboServer myqueue.o
