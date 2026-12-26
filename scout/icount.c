/* icount: run a command and print the user-space instructions it retired (perf_event_open, inherited by children and threads). */
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
int main(int argc, char **argv) {
	struct perf_event_attr a; memset(&a, 0, sizeof a);
	a.type = PERF_TYPE_HARDWARE; a.size = sizeof a; a.config = PERF_COUNT_HW_INSTRUCTIONS;
	a.disabled = 1; a.exclude_kernel = 1; a.exclude_hv = 1; a.inherit = 1; a.enable_on_exec = 1;
	int fd = syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
	if (fd < 0) { perror("perf_event_open"); return 2; }
	pid_t p = fork();
	if (p == 0) { execvp(argv[1], argv + 1); perror("exec"); _exit(127); }
	int st; waitpid(p, &st, 0);
	uint64_t n = 0; if (read(fd, &n, sizeof n) != sizeof n) return 2;
	fprintf(stderr, "instructions %llu\n", (unsigned long long)n);
	return WEXITSTATUS(st);
}
