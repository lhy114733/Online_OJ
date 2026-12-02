#pragma once

#include <iostream>
#include <fstream>
#include <unordered_map>
#include <string>
#include <vector>

#include <cassert>


#include "../comm/util.hpp"
#include "../comm/log.hpp"


const std::string questins_list = "./questions/questions.list";
const std::string questins_path = "./questions/";

namespace ns_model 
{
    using namespace ns_util;
    using namespace ns_log;
    struct Question
    {
        std::string number;
        std::string title;  //题目的标题
        std::string star;   //难度: 简单 中等 困难
        int cpu_limit;      //题目的时间要求(S)
        int mem_limit;      //题目的空间要去(KB)
        std::string desc;   //题目的描述
        std::string header; //题目预设给用户在线编辑器的代码
        std::string tail;   //题目的测试用例，需要和header拼接，形成完整代码
    };

    class Model 
    {
        private:
        std::unordered_map<std::string,Question> _questions;
        public:
        Model()
        {
            assert(LoadQuestionList(questins_list));
        }
        bool LoadQuestionList(const std::string& list_file_name)
        {
            std::ifstream in(list_file_name);
            if(!in.is_open())
            {
                LOG(ERROR) << "题目列表文件打开失败: " << list_file_name << "\n";
                return false;
            }

            std::string line;
            std::vector<std::string> tokens;
            Question q;
            while(std::getline(in , line))
            {
                tokens.clear();
                StringUtil::SplitString(line, &tokens, " ");
                if(tokens.size() != 5)
                {
                    LOG(WARNING) << "题目列表该行格式错误, 已跳过: " << line << "\n";
                    continue;
                }
                q.number = tokens[0];
                q.title = tokens[1];
                q.star = tokens[2];
                q.cpu_limit = stoi(tokens[3]);
                q.mem_limit = stoi(tokens[4]);

                std::string path = questins_path;
                path += q.number;
                path += "/";

                FileUtil::ReadFile(path+"desc.txt", &(q.desc), true);
                FileUtil::ReadFile(path+"header.cpp", &(q.header), true);
                FileUtil::ReadFile(path+"tail.cpp", &(q.tail), true);

                _questions.insert({q.number,q}); //{}的作用
            }
            LOG(INFO) << "题库加载成功, 共 " << _questions.size() << " 道题\n";
            in.close();
            return true;
        }
        bool GetAllQuestions(std::vector<Question>* out)
        {
            if(_questions.size() == 0)
            {
                LOG(WARNING) << "获取题目列表失败: 题库为空\n";
                return false;
            }
            for(auto &q : _questions)
            {
                out->push_back(q.second); //注意把哈希表插入到vector
            }
            return true;
        }
        bool GetOneQuestion(const std::string& number , Question* out)
        {
            auto iter = _questions.find(number);
            if(iter == _questions.end()){
                LOG(WARNING) << "没有该题目: " << number << "\n";
                return false;
            }
            (*out) = iter->second;
            return true;
        }
    };
}