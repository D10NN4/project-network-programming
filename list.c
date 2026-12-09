#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "list.h"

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
