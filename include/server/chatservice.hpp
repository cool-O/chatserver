#ifndef CHATSRVICE_H
#define CHATSERVICE_H
#include"usermodel.hpp"
#include <unordered_map>
#include"friendmodel.hpp"
#include"groupmodel.hpp"
#include <muduo/net/TcpConnection.h>
#include <muduo/base/Timestamp.h>
#include <functional>
#include<mutex>

#include"redis.hpp"
#include"offlinemessagemodel.hpp"
#include "/usr/include/nlohmann/json.hpp"  // 使用绝对路径

using json = nlohmann::json;
using namespace std;
using namespace muduo;
using namespace muduo::net;

using MsgHandler = std::function<void(const TcpConnectionPtr &conn, json &js, Timestamp)>;

class ChatService
{
public:
    static ChatService* instance();
    void login(const TcpConnectionPtr &conn, json &js, Timestamp time);
    //注册
    void reg(const TcpConnectionPtr &conn, json &js, Timestamp time);
    //一对一聊天业务
    void oneChat(const TcpConnectionPtr &conn,json &js,Timestamp time);
    MsgHandler getHandler(int msgid);
    //添加好友业务
    void addFriend(const TcpConnectionPtr &conn,json &js,Timestamp time);
    //创建群组业务
    void createGroup(const TcpConnectionPtr &conn, json &js, Timestamp time);
    //群组聊天业务
    void groupChat(const TcpConnectionPtr &conn, json &js, Timestamp time);
    //加入群组业务
    void addGroup(const TcpConnectionPtr &conn, json &js, Timestamp time);
    //处理注销业务
    void loginout(const TcpConnectionPtr &conn,json &js,Timestamp time);
     //在redis信息队列中获取订阅的信息
    void handleRedisSubscribeMessage(int userid,string msg);
    //服务器异常后 业务重置方法
    void reset();
    //处理客户端异常退出
   void clientCloseException(const TcpConnectionPtr &conn);
private:
    ChatService();
    unordered_map<int, MsgHandler> _msgHandlerMap;
    //存储在线用户的通信连接
    unordered_map<int,TcpConnectionPtr>_userConnMap;
    //定义互斥锁 保证_userConnMap的安全
    mutex _connMutex;
    //数据操作类
    UserModel _userModel;
    OfflineMsgModel _offlineMsgModel;
    FriendModel _friendModel;
    GroupModel _groupModel;

    //redis操作对象
    Redis _redis;
};

#endif