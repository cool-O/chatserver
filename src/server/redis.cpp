#include"redis.hpp"
#include<iostream>
using namespace std;
Redis::Redis():_publish_context(nullptr),_subcribe_context(nullptr){

}

Redis::~Redis(){
    if(_publish_context !=nullptr){
        redisFree(_publish_context);
    }
    if(_subcribe_context !=nullptr){
        redisFree(_subcribe_context);
    }
}

bool Redis::connect(){
    //负责publish发布上下文连接
    _publish_context =redisConnect("127.0.0.1",6379);
    if(nullptr==_publish_context){
        cerr<<"connect redis failed!"<<endl;
        return false;
    }
    //负责subscribe订阅信息的上下文连接
    _subcribe_context =redisConnect("127.0.0.1",6379);
    if(nullptr==_subcribe_context){
        cerr<<"connect redis failed!"<<endl;
        return false;
    }
    thread t([&](){
        observer_channel_message();
    });
    //再单独的线程中 监听通道上的事件
    t.detach();

    cout<<"connect redis-server success!"<<endl;

    return true;
}
bool Redis::publish(int channel,string message){
    redisReply *reply=(redisReply*)redisCommand(_publish_context,"PUBLISH %d %s",channel,message.c_str());
        if(nullptr==reply){
            cerr<<"publish command failed!"<<endl;
            return false;
        }
        freeReplyObject(reply);
        return true;

}
//向redis指定的通道subscribe订阅信息
bool Redis::subscribe(int channel){
    //SUBCRIBE命令本身会造成线程阻塞等待通道里面发生信息 这里只订阅通道 不接收通道信息
    //通道信息的接收专门在observer_channel_message函数中的独立线程中进行
    //只负责发送命令 不阻塞接收redis server相应信息 否则和notifyMsg线程抢占相应资源
    if(REDIS_ERR==redisAppendCommand(this->_subcribe_context,"SUBSCRIBE %d",channel)){
        cerr<<"subscribe command failed!"<<endl;
        return false;
    }
    //redisBufferWrite可循环发送缓冲区 直到缓冲区数据发送完毕done被置为1
    int done=0;
    while(!done){
        if(REDIS_ERR==redisBufferWrite(this->_subcribe_context,&done)){
            cerr<<"subcribe command failed!"<<endl;
            return false;
        }
    }
    return true;
}
//向redis指定的通道unsubscribe取消订阅信息
bool Redis::unsubscribe(int channel){
    if(REDIS_ERR==redisAppendCommand(this->_subcribe_context,"UNSUBSCRIBE %d",channel)){
        cerr<<"unsubscribe command failed!"<<endl;
        return false;
    }
    //redisBufferWrite可循环发送缓冲区 直到缓冲区数据发送完毕done被置为1
    int done=0;
    while(!done){
        if(REDIS_ERR==redisBufferWrite(this->_subcribe_context,&done)){
            cerr<<"unsubcribe command failed!"<<endl;
            return false;
        }
    }
    return true;
}
//在独立线程中接收订阅通道中的信息
void Redis::observer_channel_message(){
    redisReply *reply=nullptr;
    while(REDIS_OK==redisGetReply(this->_subcribe_context,(void **)&reply)){
        //订阅收到的信息是一个带三元素的数组
        if(reply!=nullptr && reply->element[2]!=nullptr && reply->element[2]->str !=nullptr){
            _notify_message_handler(atoi(reply->element[1]->str),reply->element[2]->str);
        }
        freeReplyObject(reply);
    }
    cerr<<">>>>>>>>>> observer_channel_message quit <<<<<<<<<<"<<endl;
}
void Redis::init_notify_handler(function<void(int,string)> fn){
    this->_notify_message_handler=fn;
}