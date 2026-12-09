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

/*
 * Releases a shared reader lock. When the final active reader finishes,
 * rw_lock is unlocked so waiting writer threads can proceed.
 */
static void end_read() {
   pthread_mutex_lock(&mutex);
   numReaders--;
   if (numReaders == 0) {
      pthread_mutex_unlock(&rw_lock);
   }
   pthread_mutex_unlock(&mutex);
}

/*
 * Helper to check whether a target socket descriptor is already present
 * in the deduplicated recipient list during message routing.
 */
static bool socket_in_list(int *list, int count, int sock) {
   for (int i = 0; i < count; i++) {
      if (list[i] == sock) return true;
   }
   return false;
}

/*
 * Trims leading and trailing whitespace characters in-place from a string.
 */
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

/*
 * Main worker thread routine spawned for each connected client.
 * Registers the client as a guest in the default room, parses incoming
 * protocol commands, updates shared room/user/DM lists safely, and routes
 * chat messages to connected peers.
 */
void *client_receive(void *ptr) {
   // Copy the heap-allocated client socket descriptor and free the pointer
   int client = *(int *)ptr;
   free(ptr);

   int received, i;
   char buffer[MAXBUFF], sbuffer[MAXBUFF];
   char tmpbuf[MAXBUFF];
   char cmd[MAXBUFF], username[30];
   char *arguments[80];

   // Send the welcome Message of the Day and initial prompt
   send(client, server_MOTD, strlen(server_MOTD), 0);

   // --- INITIAL REGISTRATION (WRITE OPERATION) ---
   // Acquire exclusive writer lock before modifying global user and room lists
   pthread_mutex_lock(&rw_lock);
   snprintf(username, sizeof(username), "guest%d", client);
   head = insertFirstU(head, client, username);

   // Locate the newly created user node and add them to the default "Lobby" room
   struct node *me = findUBySocket(head, client);
   struct room *lobby = findRoom(room_head, DEFAULT_ROOM);
   if (lobby != NULL && me != NULL) {
      addUserToRoom(lobby, me);
   }
   pthread_mutex_unlock(&rw_lock);

   // --- MAIN CLIENT COMMAND & CHAT LOOP ---
   while (1) {
      memset(buffer, 0, sizeof(buffer));
      received = read(client, buffer, MAXBUFF - 1);

      // Handle abrupt client disconnects (e.g., Ctrl-C or closed telnet window)
      if (received <= 0) {
         // Acquire writer lock to safely unlink user from all rooms, DMs, and global list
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

      // Null-terminate received payload and preserve an untokenized copy in sbuffer
      buffer[received] = '\0';
      strcpy(cmd, buffer);
      strcpy(sbuffer, buffer);

      // --- INPUT TOKENIZATION ---
      // Split input string on whitespace/newlines into arguments[0] (command) and arguments[1] (target)
      i = 0;
      arguments[0] = strtok(cmd, delimiters);
      while (arguments[i] != NULL && i < 79) {
         arguments[i] = trimwhitespace(arguments[i]);
         arguments[++i] = strtok(NULL, delimiters);
      }

      // Ignore blank lines (user pressed Enter with no command) and re-prompt
      if (arguments[0] == NULL) {
         snprintf(buffer, MAXBUFF, "chat>");
         send(client, buffer, strlen(buffer), 0);
         continue;
      }

      // --- COMMAND DISPATCH ---

      if (strcmp(arguments[0], "create") == 0) {
         // Validate room name argument presence and length
         if (arguments[1] == NULL) {
            snprintf(buffer, MAXBUFF, "Usage: create <room>\nchat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
         }
         if (strlen(arguments[1]) > MAX_NAME_LEN) {
            snprintf(buffer, MAXBUFF, "Error: Room name cannot exceed %d characters.\nchat>", MAX_NAME_LEN);
            send(client, buffer, strlen(buffer), 0);
            continue;
         }

         printf("create room: %s\n", arguments[1]);
         // Acquire exclusive writer lock to insert a new room into room_head
         pthread_mutex_lock(&rw_lock);
         room_head = insertRoom(room_head, arguments[1]);
         pthread_mutex_unlock(&rw_lock);

         snprintf(buffer, MAXBUFF, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "join") == 0) {
         // Validate room name argument
         if (arguments[1] == NULL || strlen(arguments[1]) > MAX_NAME_LEN) {
            snprintf(buffer, MAXBUFF, "Error: Invalid room name.\nchat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
         }

         printf("join room: %s\n", arguments[1]);
         // Acquire exclusive writer lock to link the user node into the target room
         pthread_mutex_lock(&rw_lock);
         struct room *r = findRoom(room_head, arguments[1]);
         struct node *curr = findUBySocket(head, client);
         if (r != NULL && curr != NULL) {
            addUserToRoom(r, curr);
         } else {
            snprintf(buffer, MAXBUFF, "Room '%s' does not exist.\nchat>", arguments[1]);
            pthread_mutex_unlock(&rw_lock);
            send(client, buffer, strlen(buffer), 0);
            continue;
         }
         pthread_mutex_unlock(&rw_lock);

         snprintf(buffer, MAXBUFF, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "leave") == 0) {
         // Validate room name argument
         if (arguments[1] == NULL || strlen(arguments[1]) > MAX_NAME_LEN) {
            snprintf(buffer, MAXBUFF, "Error: Invalid room name.\nchat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
         }

         printf("leave room: %s\n", arguments[1]);
         // Acquire exclusive writer lock to remove the user's link from the room
         pthread_mutex_lock(&rw_lock);
         struct room *r = findRoom(room_head, arguments[1]);
         struct node *curr = findUBySocket(head, client);
         if (r != NULL && curr != NULL) {
            removeUserFromRoom(r, curr);
         }
         pthread_mutex_unlock(&rw_lock);

         snprintf(buffer, MAXBUFF, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "connect") == 0) {
         // Validate target username argument
         if (arguments[1] == NULL || strlen(arguments[1]) > MAX_NAME_LEN) {
            snprintf(buffer, MAXBUFF, "Error: Invalid username.\nchat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
         }

         printf("connect to user: %s\n", arguments[1]);
         // Acquire exclusive writer lock to establish a direct-message (DM) link
         pthread_mutex_lock(&rw_lock);
         struct node *target = findU(head, arguments[1]);
         struct node *curr = findUBySocket(head, client);
         if (target != NULL && curr != NULL && target != curr) {
            addDM(curr, target);
         } else {
            snprintf(buffer, MAXBUFF, "User '%s' not found or invalid.\nchat>", arguments[1]);
            pthread_mutex_unlock(&rw_lock);
            send(client, buffer, strlen(buffer), 0);
            continue;
         }
         pthread_mutex_unlock(&rw_lock);

         snprintf(buffer, MAXBUFF, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "disconnect") == 0) {
         // Validate target username argument
         if (arguments[1] == NULL || strlen(arguments[1]) > MAX_NAME_LEN) {
            snprintf(buffer, MAXBUFF, "Error: Invalid username.\nchat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
         }

         printf("disconnect from user: %s\n", arguments[1]);
         // Acquire exclusive writer lock to remove the DM link from the user's dm_head
         pthread_mutex_lock(&rw_lock);
         struct node *target = findU(head, arguments[1]);
         struct node *curr = findUBySocket(head, client);
         if (target != NULL && curr != NULL) {
            removeDM(curr, target);
         }
         pthread_mutex_unlock(&rw_lock);

         snprintf(buffer, MAXBUFF, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "rooms") == 0) {
         printf("List all the rooms\n");
         int offset = 0;

         // Acquire shared reader lock while traversing room_head
         start_read();
         struct room *r = room_head;
         while (r != NULL && offset < MAXBUFF - 50) {
            offset += snprintf(buffer + offset, MAXBUFF - offset, "%s\n", r->name);
            r = r->next;
         }
         end_read();

         snprintf(buffer + offset, MAXBUFF - offset, "chat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "users") == 0) {
         printf("List all the users\n");
         int offset = 0;

         // Acquire shared reader lock while traversing the global user list
         start_read();
         struct node *u = head;
         while (u != NULL && offset < MAXBUFF - 50) {
            offset += snprintf(buffer + offset, MAXBUFF - offset, "%s\n", u->username);
            u = u->next;
         }
         end_read();

         snprintf(buffer + offset, MAXBUFF - offset, "chat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "login") == 0) {
         // Validate new username presence and maximum length
         if (arguments[1] == NULL) {
            snprintf(buffer, MAXBUFF, "Usage: login <username>\nchat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
         }
         if (strlen(arguments[1]) > MAX_NAME_LEN) {
            snprintf(buffer, MAXBUFF, "Error: Username cannot exceed %d characters.\nchat>", MAX_NAME_LEN);
            send(client, buffer, strlen(buffer), 0);
            continue;
         }

         // Acquire exclusive writer lock to atomically check uniqueness and rename user
         pthread_mutex_lock(&rw_lock);
         if (findU(head, arguments[1]) != NULL) {
            snprintf(buffer, MAXBUFF, "Error: Username '%s' is already taken.\nchat>", arguments[1]);
            pthread_mutex_unlock(&rw_lock);
            send(client, buffer, strlen(buffer), 0);
            continue;
         }
         struct node *curr = findUBySocket(head, client);
         if (curr != NULL) {
            // Rooms and DM lists store pointers to curr, so updating username here updates everywhere
            strncpy(curr->username, arguments[1], sizeof(curr->username) - 1);
            curr->username[sizeof(curr->username) - 1] = '\0';
         }
         pthread_mutex_unlock(&rw_lock);

         snprintf(buffer, MAXBUFF, "\nchat>");
         send(client, buffer, strlen(buffer), 0);
      }
      else if (strcmp(arguments[0], "help") == 0) {
         // Send command reference guide to the requesting client
         snprintf(buffer, MAXBUFF,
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
         // Acquire exclusive writer lock to clean up all user memberships before closing socket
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
         // --- SELECTIVE CHAT MESSAGE DELIVERY ---
         // Any unrecognized command is treated as chat text and sent only to users
         // sharing at least one room or active DM connection with the sender.
         char *clean_msg = trimwhitespace(sbuffer);
         if (strlen(clean_msg) == 0) {
            snprintf(buffer, MAXBUFF, "chat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
         }

         // Acquire shared reader lock while inspecting rooms and DM connections
         start_read();
         struct node *sender = findUBySocket(head, client);
         if (sender != NULL) {
            snprintf(tmpbuf, MAXBUFF, "\n::%s> %s\nchat>", sender->username, clean_msg);

            int recipients[max_clients];
            int rec_count = 0;

            // Step 1: Collect unique socket descriptors from all rooms the sender belongs to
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

            // Step 2: Collect unique socket descriptors from the sender's direct-message (DM) list
            struct user_link *dm = sender->dm_head;
            while (dm != NULL) {
               if (dm->user->socket != client &&
                   !socket_in_list(recipients, rec_count, dm->user->socket)) {
                  recipients[rec_count++] = dm->user->socket;
               }
               dm = dm->next;
            }

            // Step 3: Deliver the formatted message once to each unique recipient
            for (int k = 0; k < rec_count; k++) {
               send(recipients[k], tmpbuf, strlen(tmpbuf), 0);
            }
         }
         end_read();

         // Re-prompt the sender
         snprintf(buffer, MAXBUFF, "chat>");
         send(client, buffer, strlen(buffer), 0);
      }
   }
   return NULL;
}