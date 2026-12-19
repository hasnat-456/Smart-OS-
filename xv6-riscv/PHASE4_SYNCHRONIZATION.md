# SmartOS Phase 4 - Synchronization

## 1. Synchronization API

SmartOS provides mutex and semaphore system calls to user programs.

### Mutex operations

- mutex_create(): creates a mutex and returns its handle.
- mutex_lock(handle): acquires the mutex or blocks while it is held.
- mutex_unlock(handle): releases a mutex owned by the calling process.
- mutex_destroy(handle): destroys an unlocked mutex when it has no waiters.

Mutexes track their owning process. Recursive locking and invalid unlock
operations are rejected. A process's held mutexes are released during
process exit.

### Semaphore operations

- sem_create(initial, maximum): creates a counting semaphore.
- sem_wait(handle): blocks while the value is zero, then decrements it.
- sem_post(handle): increments the value when it is below its maximum
  and wakes waiting processes.
- sem_destroy(handle): destroys a semaphore when it has no waiters.

A binary semaphore uses a maximum value of one. A counting semaphore
uses a maximum greater than one. Semaphores do not have process ownership.

## 2. Blocking and wakeup

Contended mutex and zero-valued semaphore waits sleep in the kernel.
Unlock and post operations wake waiting processes. The kernel uses its
sleep/wakeup mechanism to coordinate blocking and resumption.

The implementation does not promise FIFO wakeup or acquisition order.
Applications must not depend on a particular waiter being selected first.

## 3. Handle and lifecycle rules

Handles must refer to a currently allocated synchronization object.
Invalid and stale handles must not be used. A mutex must be unlocked by
its owner. A mutex must not be destroyed while locked or while waiters
remain. A semaphore must not be destroyed while waiters remain.

Programs should wait for all child processes to finish before destroying
synchronization objects they use.

## 4. Shared state in demonstrations

The xv6 fork operation gives a child its own user-memory address space.
Ordinary global variables and arrays are therefore not shared between
these demo processes.

The demonstrations use small files as shared state. Each process opens
the shared file independently. A mutex protects each shared
read-modify-write operation, except in the deliberately unsynchronized
race-condition test.

## 5. Demonstrations

### Producer-Consumer

A bounded circular queue is stored in `pc.dat`. The `empty` counting
semaphore tracks available spaces, and `full` tracks available items.
A mutex protects queue updates.

### Reader-Writer

The shared value and reader count are stored in `rw.dat`. A reader-count
mutex protects changes to the reader count. The first reader acquires
the resource mutex, and the last reader releases it. Writers acquire
the resource mutex for exclusive access.

This is a reader-preference policy. Writers can experience starvation
if readers continue arriving.

### Dining Philosophers

Five binary semaphores represent the forks. Each philosopher acquires
the lower-numbered fork before the higher-numbered fork. This consistent
resource ordering prevents circular wait.

### Printer Spooler

Two producer processes submit jobs to a bounded queue in `spool.dat`.
A printer process consumes the jobs. Empty/full semaphores and a mutex
coordinate queue access.

### Bank Account Transactions

Two account balances are stored in `bank.dat`. A mutex protects
deposits, withdrawals, and transfers. A transfer updates both balances
inside one critical section.

### Race Condition

Two processes deliberately read the same counter value before either
writes its update. This demonstrates a lost update. The test then repeats
increments while holding a mutex and checks the final counter value.
