#include "server.h"

#define DEFAULT_ROOM "Lobby"

// USE THESE LOCKS AND COUNTER TO SYNCHRONIZE
extern int numReaders;
extern pthread_mutex_t rw_lock;
extern pthread_mutex_t mutex;

extern struct node *head;
extern struct room *room_head;
extern char *server_MOTD;


/*
 *Main thread for each client.  Receives all messages
 *and passes the data off to the correct function.  Receives
 *a pointer to the file descriptor for the socket the thread
 *should listen on
 */

static void start_read() {
   pthread_mutex_lock(&mutex);
   numReaders++;
   if (numReaders == 1) {
      pthread_mutex_lock(&rw_lock);
   }
   pthread_mutex_unlock(&mutex);
}

static void end_read() {
   pthread_mutex_lock(&mutex);
   numReaders--;
   if (numReaders == 0) {
      pthread_mutex_unlock(&rw_lock);
   }
   pthread_mutex_unlock(&mutex);
}

static bool socket_in_list(int *list, int count, int sock) {
   for (int i = 0; i < count; i++) {
      if (list[i] == sock) return true;
   }
   return false;
}

char *trimwhitespace(char *str)
{
  char *end;

  // Trim leading space
  while(isspace((unsigned char)*str)) str++;

  if(*str == 0)  // All spaces?
    return str;

  // Trim trailing space
  end = str + strlen(str) - 1;
  while(end > str && isspace((unsigned char)*end)) end--;

  // Write new null terminator character
  end[1] = '\0';

  return str;
}

void *client_receive(void *ptr) {
   int client = *(int *)ptr;
   free(ptr);

   int received, i;
   char buffer[MAXBUFF], sbuffer[MAXBUFF];
   char tmpbuf[MAXBUFF];
   char cmd[MAXBUFF], username[30];
   char *arguments[80];

   send(client, server_MOTD, strlen(server_MOTD), 0);

   // Create guest user and add to Lobby
   pthread_mutex_lock(&rw_lock);
   sprintf(username, "guest%d", client);
   head = insertFirstU(head, client, username);
   struct node *me = findUBySocket(head, client);
   struct room *lobby = findRoom(room_head, DEFAULT_ROOM);
   if (lobby != NULL && me != NULL) {
      addUserToRoom(lobby, me);
   }
   pthread_mutex_unlock(&rw_lock);

   while (1) {
      memset(buffer, 0, sizeof(buffer));
      received = read(client, buffer, MAXBUFF - 1);

      if (received <= 0) {
         // Client disconnected unexpectedly
         pthread_mutex_lock(&rw_lock);
         struct node *curr = findUBySocket(head, client);
         if (curr != NULL) {
            removeUserFromAllRooms(room_head, curr);
            removeUserFromAllDMs(head, curr);
            head = deleteU(head, client);
         }
         pthread_mutex_unlock(&rw_lock);
         close(client);
         return NULL;
      }

      buffer[received] = '\0';
      strcpy(cmd, buffer);
      strcpy(sbuffer, buffer);

      // Tokenize input
      i = 0;
      arguments[0] = strtok(cmd, delimiters);
      while (arguments[i] != NULL && i < 79) {
         arguments[i] = trimwhitespace(arguments[i]);
         arguments[++i] = strtok(NULL, delimiters);
      }

      if (arguments[0] == NULL) {
         sprintf(buffer, "chat>");
         send(client, buffer, strlen(buffer), 0);
         continue;
      }

      if (strcmp(arguments[0], "create") == 0) {
         if (arguments[1] != NULL) {
            printf("create room: %s\n", arguments[1]);
            pthread_mutex_lock(&rw_lock);
            room_head = insertRoom(room_head, arguments[1]);
            pthread_mutex_unlock(&rw_lock);
         }
         sprintf(buffer, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "join") == 0) {
         if (arguments[1] != NULL) {
            printf("join room: %s\n", arguments[1]);
            pthread_mutex_lock(&rw_lock);
            struct room *r = findRoom(room_head, arguments[1]);
            struct node *curr = findUBySocket(head, client);
            if (r != NULL && curr != NULL) {
               addUserToRoom(r, curr);
            } else {
               sprintf(buffer, "Room '%s' does not exist.\nchat>", arguments[1]);
               pthread_mutex_unlock(&rw_lock);
               send(client, buffer, strlen(buffer), 0);
               continue;
            }
            pthread_mutex_unlock(&rw_lock);
         }
         sprintf(buffer, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "leave") == 0) {
         if (arguments[1] != NULL) {
            printf("leave room: %s\n", arguments[1]);
            pthread_mutex_lock(&rw_lock);
            struct room *r = findRoom(room_head, arguments[1]);
            struct node *curr = findUBySocket(head, client);
            if (r != NULL && curr != NULL) {
               removeUserFromRoom(r, curr);
            }
            pthread_mutex_unlock(&rw_lock);
         }
         sprintf(buffer, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "connect") == 0) {
         if (arguments[1] != NULL) {
            printf("connect to user: %s\n", arguments[1]);
            pthread_mutex_lock(&rw_lock);
            struct node *target = findU(head, arguments[1]);
            struct node *curr = findUBySocket(head, client);
            if (target != NULL && curr != NULL && target != curr) {
               addDM(curr, target);
            } else {
               sprintf(buffer, "User '%s' not found.\nchat>", arguments[1]);
               pthread_mutex_unlock(&rw_lock);
               send(client, buffer, strlen(buffer), 0);
               continue;
            }
            pthread_mutex_unlock(&rw_lock);
         }
         sprintf(buffer, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "disconnect") == 0) {
         if (arguments[1] != NULL) {
            printf("disconnect from user: %s\n", arguments[1]);
            pthread_mutex_lock(&rw_lock);
            struct node *target = findU(head, arguments[1]);
            struct node *curr = findUBySocket(head, client);
            if (target != NULL && curr != NULL) {
               removeDM(curr, target);
            }
            pthread_mutex_unlock(&rw_lock);
         }
         sprintf(buffer, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "rooms") == 0) {
         printf("List all the rooms\n");
         buffer[0] = '\0';

         start_read();
         struct room *r = room_head;
         while (r != NULL) {
            strcat(buffer, r->name);
            strcat(buffer, "\n");
            r = r->next;
         }
         end_read();

         strcat(buffer, "chat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "users") == 0) {
         printf("List all the users\n");
         buffer[0] = '\0';

         start_read();
         struct node *u = head;
         while (u != NULL) {
            strcat(buffer, u->username);
            strcat(buffer, "\n");
            u = u->next;
         }
         end_read();

         strcat(buffer, "chat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "login") == 0) {
         if (arguments[1] != NULL) {
            pthread_mutex_lock(&rw_lock);
            if (findU(head, arguments[1]) != NULL) {
               sprintf(buffer, "Username '%s' is already taken.\nchat>", arguments[1]);
               pthread_mutex_unlock(&rw_lock);
               send(client, buffer, strlen(buffer), 0);
               continue;
            }
            struct node *curr = findUBySocket(head, client);
            if (curr != NULL) {
               strncpy(curr->username, arguments[1], sizeof(curr->username) - 1);
               curr->username[sizeof(curr->username) - 1] = '\0';
            }
            pthread_mutex_unlock(&rw_lock);
         }
         sprintf(buffer, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "help") == 0) {
         sprintf(buffer,
                 "login <username> - \"login with username\"\n"
                 "create <room> - \"create a room\"\n"
                 "join <room> - \"join a room\"\n"
                 "leave <room> - \"leave a room\"\n"
                 "users - \"list all users\"\n"
                 "rooms - \"list all rooms\"\n"
                 "connect <user> - \"connect to user\"\n"
                 "disconnect <user> - \"disconnect from user\"\n"
                 "exit - \"exit chat\"\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "exit") == 0 || strcmp(arguments[0], "logout") == 0) {
         pthread_mutex_lock(&rw_lock);
         struct node *curr = findUBySocket(head, client);
         if (curr != NULL) {
            removeUserFromAllRooms(room_head, curr);
            removeUserFromAllDMs(head, curr);
            head = deleteU(head, client);
         }
         pthread_mutex_unlock(&rw_lock);
         close(client);
         return NULL;
      }
      else {
         // Selective message delivery to users in shared rooms or active DMs
         char *clean_msg = trimwhitespace(sbuffer);
         if (strlen(clean_msg) == 0) {
            sprintf(buffer, "chat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
         }

         start_read();
         struct node *sender = findUBySocket(head, client);
         if (sender != NULL) {
            sprintf(tmpbuf, "\n::%s> %s\nchat>", sender->username, clean_msg);

            int recipients[max_clients];
            int rec_count = 0;

            // Collect unique users in all rooms the sender belongs to
            struct room *r = room_head;
            while (r != NULL) {
               if (isUserInRoom(r, sender)) {
                  struct user_link *ul = r->users;
                  while (ul != NULL) {
                     if (ul->user->socket != client &&
                         !socket_in_list(recipients, rec_count, ul->user->socket)) {
                        recipients[rec_count++] = ul->user->socket;
                     }
                     ul = ul->next;
                  }
               }
               r = r->next;
            }

            // Collect unique users in sender's DMs
            struct user_link *dm = sender->dm_head;
            while (dm != NULL) {
               if (dm->user->socket != client &&
                   !socket_in_list(recipients, rec_count, dm->user->socket)) {
                  recipients[rec_count++] = dm->user->socket;
               }
               dm = dm->next;
            }

            for (int k = 0; k < rec_count; k++) {
               send(recipients[k], tmpbuf, strlen(tmpbuf), 0);
            }
         }
         end_read();

         sprintf(buffer, "chat>");
         send(client, buffer, strlen(buffer), 0);
      }
   }
   return NULL;
}