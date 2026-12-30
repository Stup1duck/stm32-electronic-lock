#ifndef LOCK_FSM_H
#define LOCK_FSM_H

void LockFsm_Init(void);
void LockFsm_Update(void);   /* неблокуючий; викликати в кожній ітерації main */

#endif
