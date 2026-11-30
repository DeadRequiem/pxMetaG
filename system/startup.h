#ifndef STARTUP_H
#define STARTUP_H

void on_stage_loaded(void);
void hangup_report(void);
// The development PC's file calls, empty in this build.
int PCopen(char *name, int flags, int perms);
int PCread(int fd, char *buf, int len);
int PCclose(int fd);

#endif
