chat-server: chat-server.c http-server.c http-server.h
	gcc -g -Wall -o chat-server chat-server.c http-server.c

clean:
	rm -f chat-server

.PHONY: clean
