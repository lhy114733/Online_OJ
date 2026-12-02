#include "../comm/httplib.h"
#include "compile_run.hpp"



using namespace httplib;
using namespace ns_compile_run;
using namespace ns_log;

int main(int argc, char* argv[])
{
    // 日志都用 "\n" 结尾，重定向到文件时默认是块缓冲，会看不到实时输出；
    // 打开 unitbuf 让每次输出立即落盘
    std::cout << std::unitbuf;

    if(argc != 2)
    {
        LOG(ERROR) << "启动参数错误, 用法: " << argv[0] << " <port>\n";
        return 1;
    }
    Server svr;
    svr.Post("/Compile_Run" , [](const Request& req,Response& res){
        std::string in_json = req.body;
        std::string out_json;
        if(!in_json.empty())
        {
            Compile_run::start(in_json, &out_json);
            res.set_content(out_json, "application/json;charset=utf-8");
        }
    });
    LOG(INFO) << "compile_server 启动, 监听 0.0.0.0:" << argv[1] << "\n";
    svr.listen("0.0.0.0", atoi(argv[1])); //启动http服务
}
