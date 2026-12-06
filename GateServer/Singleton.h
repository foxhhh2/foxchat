#pragma once

#include <memory>

template<class T>
class Singleton{
public:
	Singleton(const Singleton&) = delete;
	Singleton& operator=(const Singleton&) = delete;
	Singleton(Singleton&& other) = default;
	Singleton& operator=(Singleton&& other) = default;

	static T& GetInstance() {
		static T instance;
		return instance;
	}

protected:
	Singleton() = default;
};

