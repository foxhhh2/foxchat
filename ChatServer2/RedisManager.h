#pragma once

#include <sw/redis++/redis++.h>
#include "Singleton.h"

namespace rediscpp = sw::redis;

class RedisManager :public Singleton<RedisManager>{
public:
	rediscpp::Redis& get();

private:
	friend Singleton<RedisManager>;
	RedisManager();

	rediscpp::Redis m_redis;
};

