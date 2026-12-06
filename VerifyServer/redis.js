const config_module=require('./config')
const redis=require('ioredis')

const redis_client=new redis({
    host: config_module.redis_host,
    port: config_module.redis_port,
    password: config_module.redis_passwd,
    // Redis 未连接时立即报错而不是无限排队，避免 set/get 挂起导致 gRPC 一直不返回
    enableOfflineQueue: false,
    connectTimeout: 5000,
    commandTimeout: 5000
})

/**
 * 监听错误信息
 */
redis_client.on('error',function(err){
    console.log('redis client connect error')
    redis_client.quit()
})

/**
 * 根据key获取value
 * @param {*} key
 * @returns
 */
async function GetRedis(key){
    try{
        const res=await redis_client.get(key)
        if(res===null){
            console.log('redis get key: '+key+' not found')
            return null
        }
        console.log('redis get result: '+res)
        return res
    }
    catch(err){
        console.log('GetRedis error: '+err)
        return null
    }
}

/**
 * 设置key，value和过期时间
 * @param {*} key
 * @param {*} value
 * @param {*} exptime
 * @returns
 */
async function SetRedisExpire(key,value,exptime){
    try{
        await redis_client.set(key,value)
        await redis_client.expire(key,exptime)
        return true
    }
    catch(err){
        console.log('SetRedisExpire error: '+err)
        return false
    }
}

/**
 * 退出函数
 */
function QuitRedis(){
    redis_client.quit()
}

module.exports={GetRedis,QuitRedis,SetRedisExpire}