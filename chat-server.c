#include "http-server.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct reaction{
	char name[15];
	char msg[256];
}
struct post{
	int id;
	time_t timestamp;
	char name[15];
	char msg[256];
	int numreact;
	struct reaction reactions[100];
}
int lastid = 0;
char segment[10000];
struct post posts[100000];
char *recognize_path(char *request)
{
    // TODO: Implement this function
    
    if((char*)strstr(request,"GET /") == NULL)
        return NULL;
    
    int i = 5;
    while(request[i] != 0 && request[i] != ' ' && request[i] != '?'){
        segment[i-5] = request[i];
        i++;
}
    if(request[i] == '\0')
        return NULL;
    segment[i-5] = '\0';
    if(strcmp(segment,"post") == 0)
        return "post";
    if(strcmp(segment,"react") == 0)
        return "react";
    if(strcmp(segment,"chats") == 0)
        return "chats";
    return NULL;
}
time_t get_current_timestamp(void)
{
    // TODO: Implement this function
    return time(NULL);
}

void format_timestamp(time_t timestamp, char *buffer)
{
    // TODO: Implement this function
    if (buffer == NULL) {
        return;
    }   

    struct tm *tm_info = localtime(&timestamp);
    if (tm_info == NULL) {
        buffer[0] = '\0';
        return;
    }   

    strftime(buffer, 17, "%Y-%m-%d %H:%M", tm_info);
}
// start_server calls this once for every request. request is the text of the
// HTTP request, and client is the socket to write the response to.
void handle_request(char *request, int client) {
    // TODO
	char buffer[1024]
	char *ref = recognize_path(request);
	char res[1024];
	if(ref == NULL){
		strcpy(buffer,"HTTP/1.1 404 Not Found\r\n");
    
        strcat(buffer,"Content-Type: text/plain\r\n");
        strcat(buffer,"\r\n");
        strcat(buffer,"Not found\r\n");
        send(client,buffer,strlen(buffer),0);	
		return;	
	}
	if(strcmp(ref,"post") == 0){
		strcpy(buffer,"");
		char next[1024];
		for (int i = 0; i < lastid; i++){
			strcat(next,"[%d:%d] %s:%s\n",posts[i]->id,posts[i]->timestamp,posts[i]->name,posts[i]->msg);
			for(int j = 0; j < posts[i]->reactnum; j++){
				strcat(buffer,"\t\t\t%s:%s",posts[i]->reactions[i]->name,reactions[i]->msg);
			}
		}

	}
	else if(strcmp(ref,"chats") == 0){
		
	}
	else if (strcmp(ref,"reacts") == 0){


	}
	send(client_socket,buffer,strlen(buffer),0);

}

int main(int argc, char *argv[]) {
    int port = 0; // 0 lets the operating system pick an open port
    if (argc >= 2) {
        port = atoi(argv[1]);
    }
    start_server(&handle_request, port);
}
