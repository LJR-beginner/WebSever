#include "WebServer.h"
#include "logger.h"    
#include "xlog_format.h"
#include"log_fac.h"

int main() {
    //日志模块测试代码
    //LogFac& logFac = LogFac::Instance();
    //logFac.Init("log.conf");  
    //LOGDEBUG("这是 DEBUG 级别的测试日志", 123);  
    //LOGINFO("这是 INFO 级别的测试日志");
    //LOGERROR("这是 ERROR 级别的测试日志", -1);


    WebServer server("0.0.0.0", 8080, 4);
    server.start();
    return 0;
}