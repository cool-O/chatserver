#include "chatservice.hpp"
#include "muduo/base/Logging.h"
#include <iostream>
#include<vector>
using namespace std;
#include"usermodel.hpp"

#include"public.hpp"
#include"friendmodel.hpp"
using namespace std;

// 单例模式
ChatService* ChatService::instance()
{
    static ChatService service;
    return &service;
}

// 构造函数：注册消息处理器
ChatService::ChatService()
{
    _msgHandlerMap.insert({LOGIN_MSG, std::bind(&ChatService::login, this, _1, _2, _3)});
    _msgHandlerMap.insert({REG_MSG, std::bind(&ChatService::reg, this, _1, _2, _3)});
    _msgHandlerMap.insert({LOGINOUT_MSG,std::bind(&ChatService::loginout, this, _1, _2, _3)});
    _msgHandlerMap.insert({ONE_CHAT_MSG,std::bind(&ChatService::oneChat,this,_1,_2,_3)});
    _msgHandlerMap.insert({ADD_FRIEND_MSG,std::bind(&ChatService::addFriend,this,_1,_2,_3)});

    //连接redis服务器
    if(_redis.connect()){
        //设置上报信息的回调
        _redis.init_notify_handler(std::bind(&ChatService::handleRedisSubscribeMessage,this,_1,_2));
    }

}
    void ChatService::reset(){
        //把online状态用户 设置成offline
        _userModel.resetState();
    }

// 获取消息处理器
MsgHandler ChatService::getHandler(int msgid)
{
    auto it = _msgHandlerMap.find(msgid);
    if (it == _msgHandlerMap.end())
    {
        //返回一个默认的处理器 空操作
        return [=](const TcpConnectionPtr &conn,json &js,Timestamp){
            LOG_ERROR<<"msgid:"<<msgid<<"can not find handler!";
        };
    }else{
        return _msgHandlerMap[msgid];
    }
    return nullptr;
}

// 登录业务处理函数 - 这里添加实现
void ChatService::login(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int id = js.value("id", 0);
    string pwd = js.value<string>("password", "");
    User user=_userModel.query(id);
    if(user.getId()!=-1&&user.getPwd()==pwd){
        if(user.getState()=="online"){

            //该用户已经登录 不允许重复登录
             json response;
        response["msgid"]=LOGIN_MSG_ACK;
        response["errno"]=2;
        response["errmsg"]="该账号已经登录";
        conn->send(response.dump());
        }else{
            //登录成功 记录用户信息
          {  lock_guard<mutex> lock(_connMutex);
            _userConnMap.insert({id,conn});
          }
          //id用户登录成功后 向redis订阅channel（id）
          _redis.subscribe(id);

        //登陆成功 更新用户状态信息 state offline+>online
            user.setState("online");
            _userModel.updateState(user);

        json response;
        response["msgid"]=LOGIN_MSG_ACK;
        response["errno"]=0;
        response["id"]=user.getId();
        response["name"]=user.getName();
        
        //检查该用户是否有离线信息
          vector<string> vec=_offlineMsgModel.query(id);
          if(!vec.empty()){
            response["offlinemsg"]=vec;
            //读取该用户的离线信息后 删除了
            _offlineMsgModel.remove(id);
          }
          //查询用户的好友信息
          vector<User> userVec =_friendModel.query(id);
          if(!userVec.empty()){
            vector<string> vec2;
            for(User &user:userVec){
                json js;
                js["id"]=user.getId();
                js["name"]=user.getName();
                js["state"]=user.getState();
                vec2.push_back(js.dump());
            }
            response["friends"]=vec2;
          }

        conn->send(response.dump());
            }
    }else{
        //该用户不存在 用户存在但密码错误 登录失败
        json response;
        response["msgid"]=LOGIN_MSG_ACK;
        response["errno"]=1;
       
        

        conn->send(response.dump());
    }
}

// 注册业务处理函数 - 这里添加实现
void ChatService::reg(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    string name=js["name"];
    string pwd=js["password"];

    User user;
    user.setName(name);
    user.setPwd(pwd);
    bool state=_userModel.insert(user);
    if(state){
        //注册成功
        json response;
        response["msgid"]=REG_MSG_ACK;
        response["errno"]=0;
        
        
        response["id"]=user.getId();
        conn->send(response.dump());
    }
    else{
        //注册失败
         json response;
        response["msgid"]=REG_MSG_ACK;
        response["errno"]=1;
        conn->send(response.dump());
    }
}
 //处理注销业务
void  ChatService::loginout(const TcpConnectionPtr &conn,json &js,Timestamp time){
    int userid=js["id"].get<int>();
    {
        lock_guard<mutex> lock(_connMutex);
        auto it=_userConnMap.find(userid);
        if(it!=_userConnMap.end()){
            _userConnMap.erase(it);
        }
    }
    //用户注销 相当于下线 在redis中取消订阅通道
    _redis.unsubscribe(userid);

    //更新用户的状态信息
     User user(userid,"","","offline");
     _userModel.updateState(user);
    
}
//处理客户端异常退出
   // 处理客户端异常退出
void ChatService::clientCloseException(const TcpConnectionPtr &conn)
{
    int userid = -1;

    {
        lock_guard<mutex> lock(_connMutex);
        for (auto it = _userConnMap.begin(); it != _userConnMap.end(); ++it)
        {
            if (it->second == conn)
            {
                userid = it->first;
                _userConnMap.erase(it);
                break;
            }
        }
    }
    //用户注销 相当于下线 在redis中取消订阅通道
    _redis.unsubscribe(userid);

    // 强制把用户状态改为 offline
    if (userid != -1)
    {
        User user(userid, "", "", "offline");
        _userModel.updateState(user);
        LOG_INFO << "异常退出，用户" << userid << "已强制离线";
    }
}
//一对一聊天业务
    void ChatService::oneChat(const TcpConnectionPtr &conn,json &js,Timestamp time){
        int toid=js["toid"].get<int>();


{
        lock_guard<mutex> lock(_connMutex);
        auto it=_userConnMap.find(toid);
        if(it!=_userConnMap.end()){
          //toid在线，转发信息
          //服务器推送消息给toid用户
          it->second->send(js.dump()); 
          return ;
        }
    }
    //查询toid是否在线
    User user=_userModel.query(toid);
    if(user.getState()=="online"){
    _redis.publish(toid,js.dump());
    return ;
    }


         //toid不在线 存储离线信息
    _offlineMsgModel.insert(toid,js.dump());
    }

//添加好友业务
    void ChatService:: addFriend(const TcpConnectionPtr &conn,json &js,Timestamp time){
        int userid=js["id"].get<int>();
        int friendid=js["friendid"].get<int>();

        //存储好友信息
        _friendModel.insert(userid,friendid);
    }
      //创建群组业务
    void ChatService::createGroup(const TcpConnectionPtr &conn, json &js, Timestamp time){
        int userid=js["id"].get<int>();
        string name=js["groupname"];
        string desc=js["groupdesc"];
        //存储新创建的群组信息
        Group group(-1,name,desc);
        if(_groupModel.createGroup(group)){
            //存储群组创建人信息
            _groupModel.addGroup(userid,group.getId(),"creator");
        }
    }
    //加入群组业务
    void ChatService::addGroup(const TcpConnectionPtr &conn, json &js, Timestamp time){
        int userid=js["id"].get<int>();
        int groupid=js["groupid"].get<int>();
        _groupModel.addGroup(userid,groupid,"normal");
    }
    //群组聊天业务
    void ChatService:: groupChat(const TcpConnectionPtr &conn, json &js, Timestamp time){
        int userid =js["id"].get<int>();
        int groupid=js["groupid"].get<int>();
        vector<int> useridVec=_groupModel.queryGroupUsers(userid,groupid);
         lock_guard<mutex> lock(_connMutex);
        for(int id:useridVec){
           
            auto it=_userConnMap.find(id);
            if(it!=_userConnMap.end()){
                //转发群信息
                it->second->send(js.dump());
            }else{
                User user=_userModel.query(id);
                if(user.getState()=="online"){
                    _redis.publish(id,js.dump());
                }else{
                //存储离线群信息
                _offlineMsgModel.insert(id,js.dump());
                }
            }
        }
    }
   
    //在redis信息队列中获取订阅的信息
    void ChatService::handleRedisSubscribeMessage(int userid,string msg){
        json js=json::parse(msg.c_str());

        lock_guard<mutex> lock(_connMutex);
        auto it=_userConnMap.find(userid);
        if(it!=_userConnMap.end()){
            it->second->send(msg);
            return ;
        }
        _offlineMsgModel.insert(userid,msg);
    }