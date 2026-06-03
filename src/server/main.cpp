#include<iostream>
#include<signal.h>
#include"chatservice.hpp"
using namespace std;
#include"chatserver.hpp"
//处理服务器ctrl+c结束后 重置user的状态信息
void resetHandler(int){
    ChatService::instance()->reset();
    exit(0);
}
int main(){

    EventLoop loop;//epoll
    InetAddress addr("127.0.0.1",6000);
    ChatServer server(&loop,addr,"ChatServer");
    server.start();//启动服务 listenfd epoll_ctl=>epoll
    loop.loop();//epoll_wait以阻塞方式等待新用户连接 已连接用户的读写事件等

    return 0;
}