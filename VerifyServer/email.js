const nodemailer=require('nodemailer')
const config_module=require('./config')
const { log } = require('@grpc/grpc-js/build/src/logging')

/*
 * 创建发送邮件的代理
 */
let tarnsport=nodemailer.createTransport({
    host: 'smtp.163.com',
    port: 465,
    secure: true,
    auth: {
        user: config_module.email_user,     //发送方邮箱地址
        pass: config_module.email_pass      //邮箱授权码或密码
    }
})

/**
 * 发送邮件函数
 * @param {*} mail_options       // 发送邮箱地址
 * @returns
 */
function SendMail(mail_options){
    return new Promise(function(resolve,reject){
        tarnsport.sendMail(mail_options,function(error,info){
            if(error){
                console.log(error)
                reject(error)
            }
            else{
                console.log('邮件已发送：'+info.response)
                resolve(info.response)
            }
        })
    })
}

module.exports.SendMail=SendMail