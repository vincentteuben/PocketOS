#include "pocketos/pocket_os.h"
#include <memory>
#include <string.h>
int main(){auto os=std::make_unique<PocketOS>(pocket_os_platform_null());if(!os->init())return 1;if(strcmp(pocket_os_repl_output_line(*os,0),"OK.")!=0)return 2;bool video=false,network=false;for(size_t i=0;i<pocket_os_repl_command_count();++i){const auto*c=pocket_os_repl_command(i);if(strcmp(c->name,"video status")==0)video=true;if(strcmp(c->name,"network status")==0)network=true;}if(!video||network)return 3;for(int i=0;i<100;++i)os->loop();return 0;}
