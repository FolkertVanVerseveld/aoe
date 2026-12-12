#include "async.h"

#include <condition_variable>
#include <future>
#include <memory>
#include "../src/external/ctpl_stl.hpp"

// TODO thread_pool_init from C?
ctpl::thread_pool pool(4);

struct async_task {
	std::future<void*> done;

	async_task(void *(*run)(void*), void *arg)
		: done(pool.push([run](int, void *data) { return run(data); }, arg))
	{
	}
};

extern "C" struct async_task *async_start(void *(*run)(void *), void *arg)
{
	try {
		return new async_task(run, arg);
	} catch (...) {
		return nullptr;
	}
}

extern "C" int async_await(struct async_task *task, void **result)
{
	std::unique_ptr<async_task> job(task);

	try {
		void *value = job->done.get();
		if (result)
			*result = value;
		return 0;
	} catch (...) {
		return 1;
	}
}