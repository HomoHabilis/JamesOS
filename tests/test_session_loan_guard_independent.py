#!/usr/bin/env python3
"""Exercise the real session-loan guard with only the save/load buffers (host only)."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'firmware/src/instrument_session.c').read_text()
start=s.index('int br_pattern_session_loan_acquire('); brace=s.index('{',start); depth=0
for i in range(brace,len(s)):
    depth+=(s[i]=='{')-(s[i]=='}')
    if not depth:
        func=s[start:i+1];break
c='''#include <assert.h>
#include <stddef.h>
#include <string.h>
#define FM1_SESSION_LOAN_LOADED 1u
#define FM1_SESSION_LOAN_PENDING 2u
typedef struct { unsigned char data[3584]; } br_session_t;
static br_session_t br_loaded,br_pending_save;
static unsigned br_pattern_loan_mask,br_save_pending;
static int blocked;
static int br_pattern_session_scratch_blocked(void){return blocked;}
static int quiet(void *p){return *(int *)p;}
'''+func+'''
int main(void){void *l=(void*)1,*p=(void*)2; size_t n=19;int q=1;
 for(unsigned mask=4;mask<8;++mask)
   assert(!br_pattern_session_loan_acquire(mask,quiet,&q,&l,&p,&n));
 assert(l==(void*)1 && p==(void*)2 && n==19 && !br_pattern_loan_mask);
 q=0;assert(!br_pattern_session_loan_acquire(3,quiet,&q,&l,&p,&n));q=1;
 blocked=1;assert(!br_pattern_session_loan_acquire(3,quiet,&q,&l,&p,&n));blocked=0;
 br_save_pending=1;assert(!br_pattern_session_loan_acquire(3,quiet,&q,&l,&p,&n));br_save_pending=0;
 assert(l==(void*)1 && p==(void*)2 && n==19 && !br_pattern_loan_mask);
 assert(br_pattern_session_loan_acquire(3,quiet,&q,&l,&p,&n));
 assert(l==&br_loaded && p==&br_pending_save && n==sizeof(br_session_t));
 assert(!br_pattern_session_loan_acquire(3,quiet,&q,&l,&p,&n));
 return 0;}
'''
with tempfile.TemporaryDirectory(prefix='fm1-loan-') as d:
 p=Path(d);(p/'test.c').write_text(c)
 for opt in ('-O0','-O2'):
  subprocess.run(['cc','-std=c11',opt,'-Wall','-Wextra','-Werror','-fsanitize=address,undefined',str(p/'test.c'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
print('loan guard rejects removed buffer masks, unsafe ownership, and leaves outputs unchanged (host)')
