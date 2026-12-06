#ifndef AOE_ASYNC_H
#define AOE_ASYNC_H 1

#ifdef __cplusplus
extern "C" {
#endif

struct async_task;

struct async_task *async_start(void *(*run)(void*), void *arg);
int async_await(struct async_task *t, void **res);

#ifdef __cplusplus
}
#endif

#endif