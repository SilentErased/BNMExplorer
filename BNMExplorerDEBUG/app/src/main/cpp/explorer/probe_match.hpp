#pragma once
#include <cmath>
#include <cstdlib>
#include <string>
#include <algorithm>
#include <cctype>

struct ProbeQuery {
    std::string mode, text, type;
    double number{};
    bool parse(std::string m, std::string q, std::string t = "") {
        mode = m;
        type = t;
        if (q.size()>128) return false;
        if (m=="any" || m=="changed" || m=="same") return true;
        if (type=="string") { text=q; return m=="exact"; }
        if (m=="bytes") {
            text.clear();
            for(unsigned char c:q) if(!std::isspace(c)) text+=char(std::toupper(c));
            if(text.empty() || text.size()>16 || text.size()%2) return false;
            for(size_t i=0;i<text.size();i+=2)
                if(text.compare(i,2,"??") && (!std::isxdigit((unsigned char)text[i]) ||
                    !std::isxdigit((unsigned char)text[i+1]))) return false;
            return true;
        }
        if(m!="exact" || q.empty() || q.find_first_not_of("0123456789+-.eE")!=std::string::npos) return false;
        char* end=nullptr;
        number=std::strtod(q.c_str(),&end);
        text=q;
        return end==q.data()+q.size() && std::isfinite(number);
    }
    bool matches(const std::string& kind,const std::string& val,const std::string& hex,
                 const std::string& old="") const {
        if(!type.empty() && type!=kind) return false;
        if(mode=="any") return true;
        if(mode=="changed" || mode=="same") return !old.empty() && (mode=="same")== (old==hex);
        if(kind=="string") return val==text;
        if(mode=="bytes") {
            for(size_t start=0;start+text.size()<=hex.size();start+=2) {
                size_t i=0;
                while(i<text.size() && (text[i]=='?' || hex[start+i]==text[i])) ++i;
                if(i==text.size()) return true;
            }
            return false;
        }
        if(kind=="float") return float(number)==std::strtof(val.c_str(),nullptr);
        if(kind=="double") return number==std::strtod(val.c_str(),nullptr);
        if(text.find_first_of(".eE")!=std::string::npos)
            return std::abs(number)<=9007199254740991. && std::trunc(number)==number &&
                   std::to_string((long long)number)==val;
        auto n=text.find_first_not_of('0',text[0]=='+' || text[0]=='-');
        return n==std::string::npos ? val=="0" : (text[0]=='-'?"-":"")+text.substr(n)==val;
    }
};
