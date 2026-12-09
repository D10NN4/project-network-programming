#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

// Lightweight pointer wrapper for Room members & DM lists
struct user_link {
   struct node *user;
   struct user_link *next;
};

// Global User Node
struct node {
   char username[30];
   int socket;
   struct node *next;
   struct user_link *dm_head;
};

// Room Node
struct room {
   char name[30];
   struct user_link *users;
   struct room *next;
};

////USERLIST 
//insert node at the first location
struct node* insertFirstU(struct node *head, int socket, char *username);
struct node* findU(struct node *head, char *username);
struct node* findUBySocket(struct node *head, int socket);
struct node* deleteU(struct node *head, int socket);

////ROOMLIST 
struct room* insertRoom(struct room *head, char *name);
struct room* findRoom(struct room *head, char *name);
void addUserToRoom(struct room *r, struct node *user);
void removeUserFromRoom(struct room *r, struct node *user);
void removeUserFromAllRooms(struct room *head, struct node *user);
bool isUserInRoom(struct room *r, struct node *user);

////DMLIST
void addDM(struct node *user1, struct node *user2);
void removeDM(struct node *user1, struct node *user2);
void removeUserFromAllDMs(struct node *head, struct node *target);

#endif