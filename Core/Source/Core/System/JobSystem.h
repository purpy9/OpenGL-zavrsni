#ifndef JOBSYSTEM_H
#define JOBSYSTEM_H

#include <functional>

namespace Mango::JobSystem {
	void Initialize();

	void Execute(const std::function<void()>& job);

	bool IsBusy();

	void Wait();

	void Shutdown();
}

#endif // !JOBSYSTEM_H
