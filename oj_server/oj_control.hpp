#include <mutex>
#include <assert.h>

#include <jsoncpp/json/json.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/writer.h>
#include "oj_view.hpp"
#include "oj_model.hpp"

namespace ns_control 
{
    using namespace ns_view;
    using namespace ns_model;

    class Machine 
    {
        public:
        std::string _ip;
        uint16_t _port;
        uint64_t _load;
        std::mutex* _mutex; //为啥锁用指针？？？  网络服务用的httplib，确实是并发的，存在并发问题
        //std::mutex* _mutex;
        public:
        Machine():_ip(""), _port(0), _load(0), _mutex(nullptr)
        {}
        void IncLoad()
        {
            if(_mutex) _mutex->lock();
            _load++;
            if(_mutex) _mutex->unlock();
        }
        void DesLoad()
        {
            if(_mutex) _mutex->lock();
            _load--;
            if(_mutex) _mutex->unlock();
        }
        void ResetLoad()
        {
            if(_mutex) _mutex->lock();
            _load = 0;
            if(_mutex) _mutex->unlock();
        }
        uint64_t Load()
        {
            uint64_t load = 0;
            if (_mutex) _mutex->lock();
            _load = load;
            if (_mutex) _mutex->unlock();
            // 为什么不能直接返回_load??
            return load;
        }
    };

    const std::string machine_conf_file_name = "./conf/service_machine.conf";
    class LoadBlance 
    {
        private:
        std::vector<Machine> _machines;
        std::vector<int> _online;
        std::vector<int> _offline;
        std::mutex _mutex;
        private:
        bool LoadMachine()
        {
            std::ifstream in(machine_conf_file_name);
            if(!in.is_open())
            {
                std::cout << "文件打开失败" << std::endl;
                return false;
            }
            std::string line;
            int i = 0;
            while(std::getline(in, line))
            {
                std::vector<std::string> tokens;
                StringUtil::SplitString(line, &tokens, " ");
                if(tokens.size() != 2)
                {
                    std::cout << "该机器加载失败" << std::endl;
                    continue;
                }
                Machine m;
                m._ip = tokens[0];
                m._port = stoi(tokens[1]);
                m._load = 0;
                m._mutex = new std::mutex();

                _online.push_back(i++);  
                _machines.push_back(m);
            }
            in.close();
            return true;
        }
        public:
        LoadBlance()
        {
            assert(LoadMachine());
        }
        bool SmartChoice(int* id, Machine* machine) // 为啥用二级指针
        {
            _mutex.lock();
            int size = _online.size();
            if(size == 0)
            {
                _mutex.unlock();
                std::cout << "所有后端主机已离线" << std::endl;
                return false;
            }
            uint64_t min_load = _machines[_online[0]].Load();
            for(int i = 1; i < size; i++)
            {
                if(min_load > _machines[_online[i]].Load())
                {
                    min_load = _machines[_online[i]].Load(); // 最小负载
                    *id = _online[i]; // 主机id
                    *machine = _machines[_online[i]]; // 主机id对于的machine
                }
            }
            _mutex.unlock();
            return true;
        }
        void OfflineMachine(int id)
        {
            _mutex.lock();
            for(auto iter = _online.begin(); iter < _online.end(); iter++)
            {
                if(*iter == id)
                {
                    _machines[id].ResetLoad();
                    _online.erase(iter);
                    _offline.push_back(id);
                }
            }
            _mutex.unlock();
        }
        void OnlineMachine()
        {
            //我们统一上线，后面统一解决
            _mutex.lock();
            _online.insert(_online.end(), _offline.begin(), _offline.end());
            _offline.erase(_offline.begin(), _offline.end());
            _mutex.unlock();

            std::cout << "所有的主机有上线啦!" << "\n";
        }
        //for test
        void ShowMachines()
        {
             _mutex.lock();
             std::cout << "当前在线主机列表: ";
             for(auto &id : _online)
             {
                 std::cout << id << " ";
             }
             std::cout << std::endl;
             std::cout << "当前离线主机列表: ";
             for(auto &id : _offline)
             {
                 std::cout << id << " ";
             }
             std::cout << std::endl;
             _mutex.unlock();
        }
    };

    class Control 
    {
        private:
        Model _model;
        View _view;
        LoadBlance _lb;
        public:
        Control()
        {}
        bool OneQuestion(std::string number,std::string* html) //返回一个题目详细内容
        {
            Question q;
            if(!_model.GetOneQuestion(number, &q))
            {
                return false;
            }
            _view.OneExpandHtml(q, html);
            return true;
        }
        bool AllQuestions(std::string* html) //返回题目列表
        {
            std::vector<Question> qs;
            if(_model.GetAllQuestions(&qs))
            {
                return false;
            }
            _view.AllExpandHtml(qs, html);
            return true;
        }
        void Judge(const std::string& number, const std::string& in_json, std::string* out_json)
        {
            //需要调用compile server模块

            // 0. 获得要判的题目的详细信息(这是在本地的)
            Question q;
            _model.GetOneQuestion(number, &q);
            // 1. 反序列化获得的in_json(来自客户端的json)
            Json::Value in_value;
            Json::Reader reader;
            reader.parse(in_json,in_value);
            std::string code = in_value["code"].asString();
            // 2. 拼接用户提交代码和测试用例q.tail，序列化形成for_compile_json，用于编译；
            Json::Value for_compile_value;
            for_compile_value["code"] = code + '\n' + q.tail;
            for_compile_value["input"] = in_value["input"].asString();
            for_compile_value["limit_cpu"] = in_value["limit_cpu"].asInt();
            for_compile_value["limit_mem"] = in_value["limit_mem"].asInt();
            Json::StyledWriter writer;
            std::string for_compile_json = writer.write(for_compile_value);
            // 3. 负载均衡选择一个判题机器
            // 机器可能挂掉，一次只能找一个负载最低的，所以要循环找，直到全部挂掉
            while(1) 
            {
                int id;
                Machine m;
                // 这里选择负载最低的数字的时候，判断不出来主机是否挂掉(都是从online上找的)，等后边用这个主机的时候才知道有没有挂点
                _lb.SmartChoice(&id, &m);
            }

        }
        ~Control()
        {}
    };
}