#ifndef MWCC_HOST_PROBE_SETJMP_H
#define MWCC_HOST_PROBE_SETJMP_H

typedef int jmp_buf[10];
int _Setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val);
#define setjmp(env) _Setjmp(env)

#endif
