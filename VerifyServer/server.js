const message_proto = require("./proto")
const grpc=require('@grpc/grpc-js')
const const_module=require('./const')
const {v4: uuidv4}=require('uuid')
const email_module=require('./email')
const redis_module=require('./redis')

async function GetVerifyCode(call,callback){
    console.log('email is ',call.request.email)
    try{
        let uniqueId=uuidv4()
        if(uniqueId.length>4){
            uniqueId=uniqueId.substring(0,4)
        }
        const set_res=await redis_module.SetRedisExpire(const_module.code_prefix+call.request.email,uniqueId,600)
        if(!set_res){
            callback(null,{
                email: call.request.email,
                error: const_module.Errors.RedisErr
            })
            return
        }
        console.log('uniqueId is ',uniqueId)
        let text_str='您的验证码为: \r\n\t'+uniqueId+'\r\n请三分钟内完成验证'
        //发送邮件
        let mail_options={
            from: '19579630760@163.com',
            to: call.request.email,
            subject: '验证码',
            text: text_str
        }

        let send_res=await email_module.SendMail(mail_options)
        if(!send_res){
            callback(null,{
                email: call.request.email,
                error: const_module.Errors.RedisErr
            })
            return
        }
        console.log('send res is ',send_res)
        callback(null,{
            code: uniqueId,
            email: call.request.email,
            error: const_module.Errors.Success
        })
    }
    catch(error){
        console.log('catch error is ',error)
        callback(null,{
            email: call.request.email,
            error: const_module.Errors.Exception
        })
    }
}

function main(){
    let server=new grpc.Server()
    server.addService(message_proto.VerifyService.service,{get_verify_code: GetVerifyCode})
    server.bindAsync('0.0.0.0:8001',grpc.ServerCredentials.createInsecure(),()=>{
        server.start()
        console.log('grpc server started')
    })
}
main()