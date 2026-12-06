#include "RedisManager.h"
#include "ConfigManager.h"

rediscpp::Redis& RedisManager::get() {
	return m_redis;
}

RedisManager::RedisManager() :m_redis("redis://" + ConfigManager::GetInstance()["Redis"]["host"] + ":" + ConfigManager::GetInstance()["Redis"]["port"]) {
	m_redis.auth(ConfigManager::GetInstance()["Redis"]["password"]);
}