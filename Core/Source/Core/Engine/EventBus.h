#ifndef EVENTBUS_H
#define EVENTBUS_H

#include <functional>
#include <map>
#include <any>
#include <typeindex>
#include <vector>
#include <algorithm>

class EventBus
{
public:
	template<typename EventType>
	void Subscribe(void* subscriber, std::function<void(const EventType&)> callback) {
		mSubscribers[typeid(EventType)].push_back({ subscriber,[callback](const std::any& event) {
			callback(std::any_cast<const EventType&>(event));
		} });
	}

	template<typename EventType>
	void Unsubscribe(void* subscriber) {
		auto& subscribers = mSubscribers[typeid(EventType)];
		subscribers.erase(std::remove_if(subscribers.begin(), subscribers.end(),
			[subscriber](const auto& pair) { return pair.first == subscriber; }), subscribers.end());
	}

	template<typename EventType>
	void Publish(const EventType& event) {
		if (mSubscribers.count(typeid(EventType))) {
			for (const auto& sub : mSubscribers.at(typeid(EventType))) {
				sub.callback(event);
			}
		}
	}


private:
	struct Subscriber {
		void* instance;
		std::function<void(const std::any&)> callback;
	};
	std::map<std::type_index, std::vector<Subscriber>> mSubscribers;
};

#endif