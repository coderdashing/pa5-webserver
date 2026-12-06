#include "http-server.h"

// start_server calls this once for every request. request is the text of the
// HTTP request, and client is the socket to write the response to.
void handle_request(char *request, int client) {
    // TODO
}

int main(int argc, char *argv[]) {
    int port = 0; // 0 lets the operating system pick an open port
    if (argc >= 2) {
        port = atoi(argv[1]);
    }
    start_server(&handle_request, port);
}
