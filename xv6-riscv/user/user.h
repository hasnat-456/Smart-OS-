
#define SBRK_ERROR ((char *)-1)

struct stat;
struct procinfo;
struct proceventinfo;
struct schedstats;

// system calls
int fork(void);
int exit(int) __attribute__((noreturn));
int wait(int *);
int pipe(int *);
int write(int, const void *, int);
int read(int, void *, int);
int close(int);
int kill(int);
int exec(const char *, char **);
int open(const char *, int);
int mknod(const char *, short, short);
int unlink(const char *);
int fstat(int fd, struct stat *);
int link(const char *, const char *);
int mkdir(const char *);
int chdir(const char *);
int dup(int);
int getpid(void);
char *sys_sbrk(int, int);
int pause(int);
int uptime(void);
int sync(void);

// SmartOS system calls.
int getprocesscount(void);
int getprocinfo(int index, struct procinfo *info);
int getprocevent(int index, int event_index, struct proceventinfo *info);
int setpriority(int pid, int priority);
int setschedpolicy(int policy);
int getschedstats(struct schedstats *stats);

// SmartOS mutex system calls.
int mutex_create(void);
int mutex_lock(int id);
int mutex_unlock(int id);
int mutex_destroy(int id);

// SmartOS semaphore system calls.
int sem_create(int initial, int maximum);
int sem_wait(int id);
int sem_post(int id);
int sem_destroy(int id);

// SmartOS resource manager.
struct resource_state;
struct deadlock_info;
struct banker_safety_info;
struct resource_process_state;
int resource_create(int total);
int resource_request(int id, int units);
int resource_release(int id, int units);
int resource_setmax(int id, int maximum);
int resource_setmode(int mode);
int resource_detect(struct deadlock_info *info);
int resource_getstate(struct resource_state *state);
int resource_safety(struct banker_safety_info *info);
int resource_getprocess(int slot, struct resource_process_state *info);

// ulib.c
int stat(const char *, struct stat *);
char *strcpy(char *, const char *);
void *memmove(void *, const void *, int);
char *strchr(const char *, char c);
int strcmp(const char *, const char *);
char *gets(char *, int max);
uint strlen(const char *);
void *memset(void *, int, uint);
int atoi(const char *);
int memcmp(const void *, const void *, uint);
void *memcpy(void *, const void *, uint);
char *sbrk(int);
char *sbrklazy(int);

// printf.c
void fprintf(int, const char *, ...) __attribute__((format(printf, 2, 3)));
void printf(const char *, ...) __attribute__((format(printf, 1, 2)));

// umalloc.c
void *malloc(uint);
void free(void *);

