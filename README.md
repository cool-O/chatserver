# chatserver
可以工作在nginx tcp负载均衡环境中的集群聊天服务器和客户端源码 基于muduo实现 redis mysql
cd build
rm -rf *
cmake ..
make

需要nginx的tcp负载均衡
