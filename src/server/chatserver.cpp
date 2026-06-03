#include "chatserver.hpp"
#include<iostream>
#include<string>
#include"public.hpp"
#include"chatservice.hpp"
#include "muduo/base/Logging.h"  
#include <nlohmann/json.hpp>
using json = nlohmann::json;
using namespace std;
using namespace placeholders;

 ChatServer:: ChatServer(EventLoop *loop,//事件循环
               const InetAddress &listenAddr,//ip+port
               const string &nameArg) // 服务器的名字
        : _loop(loop),_server(loop, listenAddr, nameArg)
    {
        // 给服务器注册用户连接的创建和断开回调
        _server.setConnectionCallback(std::bind(&ChatServer::onConnection, this, _1));
       
        // 给服务器注册用户读写事件回调
        _server.setMessageCallback(std::bind(&ChatServer::onMessage, this, _1, _2, _3));
       
        // 设置服务器端的线程数量 1个I/O线程 3个工作线程 （muduo库会自分配线程
        _server.setThreadNum(4);
    }
//启动服务
    void ChatServer::start(){
    _server.start();
}

//上报链接相关信息的回调函数
void ChatServer::onConnection(const TcpConnectionPtr &conn)
    {

        if (conn->connected())
        {
            cout << conn->peerAddress().toIpPort() << "->" << 
            conn->localAddress().toIpPort() << "state:online" << endl;
        }
        else
        {
            ChatService::instance()->clientCloseException(conn);
            conn->shutdown();//close(fd);
           // _loop->quit();
        }
    }

    // 专门处理用户的读写事件
    // void ChatServer:: onMessage(const TcpConnectionPtr &conn, // 连接
    //                Buffer *buffer,                  // 缓冲区
    //                Timestamp time)               // 接收到数据的时间信息
    // {
    //     string buf=buffer->retrieveAllAsString();
    //     //数据的反序列化
    //     json js=json::parse(buf);
    //     //目的时 完全解耦网络模块和业务模块的代码
    //     //通过js【''msgid''】获取业务处理器handler=》conn js time
    //     auto msgHandler=ChatService::instance()->getHandler(js["msgid"].get<int>());
    //     //回调信息绑定好的事件处理器来执行相应的业务处理
    //     msgHandler(conn,js,time);
    // }
// void ChatServer::onMessage(const TcpConnectionPtr &conn,
//                            Buffer *buffer,
//                            Timestamp time)
// {
//     string buf = buffer->retrieveAllAsString();

//     // 过滤 telnet 发送的控制字符
//     for (auto it = buf.begin(); it != buf.end(); ) {
//         if ((unsigned char)*it < 32) {
//             it = buf.erase(it);
//         } else {
//             ++it;
//         }
//     }

//     if (buf.empty()) {
//         return;
//     }

//     // JSON 解析 + 异常捕获（括号完全配对，无语法错误）
//     try {
//         json js = json::parse(buf);
//         if(!js.contains("msgid") || js["msgid"].is_null())
// {
//     LOG_ERROR<<"报文缺少msgid或msgid为空";
//     return;
// }
// int msgid = js["msgid"];
//         auto msgHandler = ChatService::instance()->getHandler(msgid);
//         msgHandler(conn, js, time);
//     }
//     catch (json::parse_error &e) {
//         LOG_ERROR << "JSON 解析错误: " << buf;
//         LOG_ERROR << "错误信息: " << e.what();
//     }
//     catch (std::exception &e) {
//         LOG_ERROR << "业务异常: " << e.what();
//     }
// }
void ChatServer::onMessage(const TcpConnectionPtr &conn,
                           Buffer *buffer,
                           Timestamp time)
{
    string buf = buffer->retrieveAllAsString();

    //过滤不可见控制字符
    for (auto it = buf.begin(); it != buf.end(); ) {
        if ((unsigned char)*it < 32) {
            it = buf.erase(it);
        } else {
            ++it;
        }
    }

    if (buf.empty()) return;

    try {
        json js = json::parse(buf);
        //安全获取msgid
        int msgid = js.value("msgid", -1);
        if(msgid == -1)
        {
            LOG_ERROR<<"缺少msgid或msgid为null,data:"<<buf;
            return;
        }
        auto msgHandler = ChatService::instance()->getHandler(msgid);
        if(!msgHandler)
        {
            LOG_ERROR<<"无对应msgid:"<<msgid<<"处理器";
            return;
        }
        msgHandler(conn, js, time);
    }
    catch (json::parse_error &e) {
        LOG_ERROR << "JSON解析失败:" << buf << " err:" << e.what();
    }
    catch (std::exception &e) {
        LOG_ERROR << "业务异常:" << e.what();
    }
}