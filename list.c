#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "list.h"

///USERLIST

//insert link at the first location
struct node* insertFirstU(struct node *head, int socket, char *username) {
    
   if(findU(head,username) == NULL) {
      
       //create a link
       struct node *link = (struct node*) malloc(sizeof(struct node));

       link->socket = socket;
       strcpy(link->username, username, sizeof(link->username) - 1);
       
       //point it to old first node
       link->username[sizeof(link->username) - 1] = '\0';
       link->dm_head = NULL;
       link->next = head;

       //point first to new first node
       head = link;
 
   }
   else {
       printf("Duplicate: %s\n", username); }
   return head;
}

//find a link with given user
struct node* findU(struct node *head, char *username) {
   struct node *current = head;
   while (current != NULL) {
      if (strcmp(current->username, username) == 0) {
         return current;
      }
      current = current->next;
   }
   return NULL;
}

struct node* findUBySocket(struct node *head, int socket) {
   struct node *current = head;
   while (current != NULL) {
      if (current->socket == socket) {
         return current;
      }
      current = current->next;
   }
   return NULL;
}

struct node* deleteU(struct node *head, int socket) {
   struct node *current = head;
   struct node *prev = NULL;

   while (current != NULL) {
      if (current->socket == socket) {
         if (prev == NULL) {
            head = current->next;
         } else {
            prev->next = current->next;
         }
         // Free this user's own DM list
         struct user_link *dm = current->dm_head;
         while (dm != NULL) {
            struct user_link *tmp = dm;
            dm = dm->next;
            free(tmp);
         }
         free(current);
         return head;
      }
      prev = current;
      current = current->next;
   }
   return head;
}

////ROOMLIST

struct room* insertRoom(struct room *head, char *name) {
   if (findRoom(head, name) == NULL) {
      struct room *new_room = (struct room*) malloc(sizeof(struct room));
      strncpy(new_room->name, name, sizeof(new_room->name) - 1);
      new_room->name[sizeof(new_room->name) - 1] = '\0';
      new_room->users = NULL;
      new_room->next = head;
      head = new_room;
   }
   return head;
}

struct room* findRoom(struct room *head, char *name) {
   struct room *current = head;
   while (current != NULL) {
      if (strcmp(current->name, name) == 0) {
         return current;
      }
      current = current->next;
   }
   return NULL;
}

bool isUserInRoom(struct room *r, struct node *user) {
   if (r == NULL || user == NULL) return false;
   struct user_link *curr = r->users;
   while (curr != NULL) {
      if (curr->user == user) return true;
      curr = curr->next;
   }
   return false;
}

void addUserToRoom(struct room *r, struct node *user) {
   if (r == NULL || user == NULL || isUserInRoom(r, user)) return;
   struct user_link *link = (struct user_link*) malloc(sizeof(struct user_link));
   link->user = user;
   link->next = r->users;
   r->users = link;
}

void removeUserFromRoom(struct room *r, struct node *user) {
   if (r == NULL || user == NULL) return;
   struct user_link *curr = r->users;
   struct user_link *prev = NULL;

   while (curr != NULL) {
      if (curr->user == user) {
         if (prev == NULL) {
            r->users = curr->next;
         } else {
            prev->next = curr->next;
         }
         free(curr);
         return;
      }
      prev = curr;
      curr = curr->next;
   }
}

void removeUserFromAllRooms(struct room *head, struct node *user) {
   struct room *curr = head;
   while (curr != NULL) {
      removeUserFromRoom(curr, user);
      curr = curr->next;
   }
}

////DMLIST

void addDM(struct node *user1, struct node *user2) {
   if (user1 == NULL || user2 == NULL || user1 == user2) return;
   struct user_link *curr = user1->dm_head;
   while (curr != NULL) {
      if (curr->user == user2) return; // Already connected
      curr = curr->next;
   }
   struct user_link *link = (struct user_link*) malloc(sizeof(struct user_link));
   link->user = user2;
   link->next = user1->dm_head;
   user1->dm_head = link;
}

void removeDM(struct node *user1, struct node *user2) {
   if (user1 == NULL || user2 == NULL) return;
   struct user_link *curr = user1->dm_head;
   struct user_link *prev = NULL;

   while (curr != NULL) {
      if (curr->user == user2) {
         if (prev == NULL) {
            user1->dm_head = curr->next;
         } else {
            prev->next = curr->next;
         }
         free(curr);
         return;
      }
      prev = curr;
      curr = curr->next;
   }
}

void removeUserFromAllDMs(struct node *head, struct node *target) {
   struct node *curr = head;
   while (curr != NULL) {
      if (curr != target) {
         removeDM(curr, target);
      }
      curr = curr->next;
   }
}