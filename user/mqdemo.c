
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int qid;
  int pid;
  int status;
  char buffer[64];

  printf("\n");
  printf("========================================\n");
  printf("       XV6 KERNEL IPC MESSAGE QUEUE     \n");
  printf("========================================\n");

  qid = mq_create();

  if (qid < 0) {
    printf("[ERROR] Unable to create message queue.\n");
    exit(1);
  }

  printf("[QUEUE] Message queue created. ID: %d\n", qid);
  printf("[QUEUE] Capacity: 8 messages | Max size: 64 bytes\n\n");

  printf("[RECEIVER] Waiting for messages...\n\n");

  pid = fork();

  if (pid < 0) {
    printf("[ERROR] Fork failed.\n");
    mq_close(qid);
    exit(1);
  }

  if (pid == 0) {
    char *messages[] = {"Hello from child process!", "IPC message number two.",
                        "Kernel message queue works!"};

    for (int i = 0; i < 3; i++) {
      int len = strlen(messages[i]) + 1;

      if (mq_send(qid, messages[i], len) < 0) {
        printf("[SENDER] Message send failed.\n");
        exit(1);
      }
    }

    exit(0);
  }

  for (int i = 0; i < 3; i++) {
    int len = mq_recv(qid, buffer, sizeof(buffer));

    if (len < 0) {
      printf("[RECEIVER] Message receive failed.\n");
      break;
    }

    printf("[RECEIVER] Message %d received: %s\n", i + 1, buffer);
  }

  wait(&status);

  mq_close(qid);

  printf("\n----------------------------------------\n");
  printf("[QUEUE] Message queue closed.\n");
  printf("[DONE] IPC demonstration completed.\n");
  printf("========================================\n\n");

  exit(0);
}
