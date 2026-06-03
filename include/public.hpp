#ifndef PUBLIC_H
#define PUBLIC_H
//server 和client的公共文件
enum EnMsgType{
    LOGIN_MSG=1,//登录信息
    LOGIN_MSG_ACK,//登录相应信息
    LOGINOUT_MSG,//注销信息
    REG_MSG,//注册信息
    REG_MSG_ACK,//注册相应信息
    ONE_CHAT_MSG,//聊天信息
    ADD_FRIEND_MSG,//添加好友信息
     
    CREATE_GROUP_MSG,//创建群组
    ADD_GROUP_MSG,//加入群组
    GROUP_CHAT_MSG,//群聊天

    
};


#endif