#include "http-server.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

struct reaction{
	char name[16];
	char msg[256];
};

struct post{
	int id;
	time_t timestamp;
	char name[16];
	char msg[256];
	int numreact;
	struct reaction reactions[100];
};

int lastid = 0;
char segment[10000];
struct post *posts = NULL;
char *recognize_path(char *request)
{
    if(request == NULL || (char*)strstr(request,"GET /") == NULL)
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
    return time(NULL);
}

void format_timestamp(time_t timestamp, char *buffer)
{
    if (buffer == NULL) {
        return;
    }   

    struct tm *tm_info = localtime(&timestamp);
    if (tm_info == NULL) {
        buffer[0] = '\0';
        return;
    }   

    strftime(buffer, 21,"%Y-%m-%d %H:%M:%S", tm_info);
}

/* Simple helper to extract query param key (e.g., "user=") up to '&' or ' ' */
int read_param(char *request, char *key, char *out, int max_len)
{
	char *q = strchr(request, '?');
	char *end = strstr(request, " HTTP/");
	if(q == NULL || end == NULL || q > end)
		return -1;

	int klen = strlen(key);
	char *p = q + 1;
	while(p < end){
		if((p == q + 1 || *(p - 1) == '&') && strncmp(p, key, klen) == 0){
			char *val = p + klen;
			int len = 0;
			while(val + len < end && val[len] != '&' && val[len] != ' '){
				len++;
			}
			if(len == 0 || len > max_len)
				return -1;
			memcpy(out, val, len);
			out[len] = '\0';
			return len;
		}
		p++;
	}
	return -1;
}

void send_plain(int client, char *status, char *body)
{
	char header[256];
	sprintf(header,
	        "HTTP/1.1 %s\r\n"
	        "Content-Type: text/plain\r\n"
	        "Content-Length: %zu\r\n"
	        "\r\n",
	        status, strlen(body));
	send(client, header, strlen(header), 0);
	if(strlen(body) > 0){
		send(client, body, strlen(body), 0);
	}
}

void send_chats(int client)
{
	int cap = 4096;
	int used = 0;
	char *body = malloc(cap);
	if(body == NULL){
		send_plain(client, "500 Internal Server Error", "Server error\n");
		return;
	}
	body[0] = '\0';

	char ts[32];
	char line[1024];
	for(int i = 0; i < lastid; i++){
		format_timestamp(posts[i].timestamp, ts);
		int n = snprintf(line, sizeof(line), "[#%d %s] %s: %s\n",
		                 posts[i].id, ts, posts[i].name, posts[i].msg);
		if(n > 0){
			while(used + n + 1 > cap){
				cap *= 2;
				char *tmp = realloc(body, cap);
				if(tmp == NULL){
					free(body);
					send_plain(client, "500 Internal Server Error", "Server error\n");
					return;
				}
				body = tmp;
			}
			strcpy(body + used, line);
			used += n;
		}
		for(int j = 0; j < posts[i].numreact; j++){
			int rn = snprintf(line, sizeof(line), "\t\t\t(%s)  %s\n",
			                  posts[i].reactions[j].name, posts[i].reactions[j].msg);
			if(rn > 0){
				while(used + rn + 1 > cap){
					cap *= 2;
					char *tmp = realloc(body, cap);
					if(tmp == NULL){
						free(body);
						send_plain(client, "500 Internal Server Error", "Server error\n");
						return;
					}
					body = tmp;
				}
				strcpy(body + used, line);
				used += rn;
			}
		}
	}

	send_plain(client, "200 OK", body);
	free(body);
}
void handle_request(char *request, int client) {
int status;
	while(waitpid(-1, &status, WNOHANG) > 0){
	}

	char *ref = recognize_path(request);
	if(ref == NULL){
		pid_t pid = fork();
		if(pid == 0){
			send_plain(client, "404 Not Found", "Not found\n");
			_exit(0);
		} else if(pid < 0){
			perror("fork");
			send_plain(client, "404 Not Found", "Not found\n");
		}
		return;
	}

	if(strcmp(ref,"chats") == 0){
		pid_t pid = fork();
		if(pid == 0){
			send_chats(client);
			_exit(0);
		} else if(pid < 0){
			perror("fork");
			send_chats(client);
		}
		return;
	}

	if(strcmp(ref,"post") == 0){
		char user[16];
		char msg[256];
		if(read_param(request, "user=", user, 15) < 0 ||
		   read_param(request, "message=", msg, 255) < 0){
			pid_t pid = fork();
			if(pid == 0){
				send_plain(client, "400 Bad Request", "Bad request\n");
				_exit(0);
			} else if(pid < 0){
				perror("fork");
				send_plain(client, "400 Bad Request", "Bad request\n");
			}
			return;
		}
		if(lastid >= 100000){
			pid_t pid = fork();
			if(pid == 0){
				send_plain(client, "500 Internal Server Error", "Full\n");
				_exit(0);
			} else if(pid < 0){
				perror("fork");
				send_plain(client, "500 Internal Server Error", "Full\n");
			}
			return;
		}

		posts[lastid].id = lastid + 1;
		posts[lastid].timestamp = get_current_timestamp();
		strcpy(posts[lastid].name, user);
		strcpy(posts[lastid].msg, msg);
		posts[lastid].numreact = 0;
		lastid++;

		pid_t pid = fork();
		if(pid == 0){
			send_chats(client);
			_exit(0);
		} else if(pid < 0){
			perror("fork");
			send_chats(client);
		}
		return;
	}

	if(strcmp(ref,"react") == 0){
		char user[16];
		char msg[16];
		char id_str[16];
		if(read_param(request, "user=", user, 15) < 0 ||
		   read_param(request, "message=", msg, 15) < 0 ||
		   read_param(request, "id=", id_str, 15) < 0){
			pid_t pid = fork();
			if(pid == 0){
				send_plain(client, "400 Bad Request", "Bad request\n");
				_exit(0);
			} else if(pid < 0){
				perror("fork");
				send_plain(client, "400 Bad Request", "Bad request\n");
			}
			return;
		}

		int id = atoi(id_str);
		if(id < 1 || id > lastid){
			pid_t pid = fork();
			if(pid == 0){
				send_plain(client, "400 Bad Request", "Bad id\n");
				_exit(0);
			} else if(pid < 0){
				perror("fork");
				send_plain(client, "400 Bad Request", "Bad id\n");
			}
			return;
		}

		struct post *p = &posts[id - 1];
		if(p->numreact >= 100){
			pid_t pid = fork();
			if(pid == 0){
				send_plain(client, "500 Internal Server Error", "Full\n");
				_exit(0);
			} else if(pid < 0){
				perror("fork");
				send_plain(client, "500 Internal Server Error", "Full\n");
			}
			return;
		}

		strcpy(p->reactions[p->numreact].name, user);
		strcpy(p->reactions[p->numreact].msg, msg);
		p->numreact++;

		pid_t pid = fork();
		if(pid == 0){
			send_chats(client);
			_exit(0);
		} else if(pid < 0){
			perror("fork");
			send_chats(client);
		}
		return;
	}
}

int main(int argc, char *argv[]) {
    posts = calloc(100000, sizeof(struct post));
    if (posts == NULL) {
        perror("calloc");
        return 1;
    }
	int port = 0; // 0 lets the operating system pick an open port
    if (argc >= 2) {
        port = atoi(argv[1]);
    }
    start_server(&handle_request, port);
}
