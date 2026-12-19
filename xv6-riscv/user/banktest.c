#include "kernel/types.h"
#include "user/user.h"
#include "syncdemo.h"

struct Accounts {
  int balance[2];
};

void
bank_worker(int kind, int lock)
{
  for(int i = 0; i < 50; i++) {
    mutex_lock(lock);

    struct Accounts a;
    if(demo_read("bank.dat", &a, sizeof(a)) == 0) {
      if(kind == 0) {
        a.balance[0] += 10;
      } else if(kind == 1) {
        if(a.balance[0] >= 10)
          a.balance[0] -= 10;
      } else if(kind == 2) {
        if(a.balance[0] >= 5) {
          a.balance[0] -= 5;
          a.balance[1] += 5;
        }
      } else if(kind == 3) {
        if(a.balance[1] >= 5) {
          a.balance[1] -= 5;
          a.balance[0] += 5;
        }
      }

      demo_write("bank.dat", &a, sizeof(a));
    }

    mutex_unlock(lock);
  }
  exit(0);
}

int
main(int argc, char *argv[])
{
  struct Accounts a;
  a.balance[0] = 1000;
  a.balance[1] = 1000;
  demo_write("bank.dat", &a, sizeof(a));

  int lock = mutex_create();
  if(lock < 0) {
    printf("Bank test: mutex creation failed\n");
    exit(1);
  }

  printf("Initial balances: Account A = 1000, Account B = 1000\n");

  for(int i = 0; i < 4; i++)
    if(fork() == 0)
      bank_worker(i, lock);

  for(int i = 0; i < 4; i++)
    wait(0);

  demo_read("bank.dat", &a, sizeof(a));

  printf("Final Account A: %d\n", a.balance[0]);
  printf("Final Account B: %d\n", a.balance[1]);
  printf("Combined balance: %d (expected 2000)\n",
         a.balance[0] + a.balance[1]);

  mutex_destroy(lock);
  exit(0);
}
