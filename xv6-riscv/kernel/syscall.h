
// System call numbers
#define SYS_fork   1
#define SYS_exit   2
#define SYS_wait   3
#define SYS_pipe   4
#define SYS_read   5
#define SYS_kill   6
#define SYS_exec   7
#define SYS_fstat  8
#define SYS_chdir  9
#define SYS_dup    10
#define SYS_getpid 11
#define SYS_sbrk   12
#define SYS_pause  13
#define SYS_uptime 14
#define SYS_open   15
#define SYS_write  16
#define SYS_mknod  17
#define SYS_unlink 18
#define SYS_link   19
#define SYS_mkdir  20
#define SYS_close  21
#define SYS_sync   22

// SmartOS system calls
#define SYS_getprocesscount 23
#define SYS_getprocinfo     24
#define SYS_getprocevent    25
#define SYS_setpriority     26
#define SYS_setschedpolicy  27
#define SYS_getschedstats   28

// SmartOS mutex system calls
#define SYS_mutex_create  29
#define SYS_mutex_lock    30
#define SYS_mutex_unlock  31
#define SYS_mutex_destroy 32

// SEMPHORE
#define SYS_sem_create 33
#define SYS_sem_wait   34
#define SYS_sem_post   35
#define SYS_sem_destroy 36

// SmartOS resource manager system calls.
#define SYS_resource_create 37
#define SYS_resource_request 38
#define SYS_resource_release 39
#define SYS_resource_setmax 40
#define SYS_resource_setmode 41
#define SYS_resource_detect 42
#define SYS_resource_getstate 43
#define SYS_resource_safety 44
#define SYS_resource_getprocess 45
