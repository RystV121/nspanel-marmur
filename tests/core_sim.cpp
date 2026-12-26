#include "core.h"
#include <iostream>
#include <sstream>
#include <algorithm>
using namespace marmur_core;
// script on stdin: set K V... | press x y | drag x y | up | wait ms | btn side 0/1 | local l r | clock h m wd d mo | online 0/1 | shot name | ready
int main(){ Core c; Clock k; uint32_t t=1000; std::string line; c.version="0.2.0"; c.wifi="-58 dBm"; c.ip="10.0.0.2";
 c.on_event=[&](auto a,auto b,auto v){ std::cout<<"EVENT "<<a<<"|"<<b<<"|"<<v<<"\n"; };
 c.on_relay_left=[]{std::cout<<"RELAY L\n";}; c.on_relay_right=[]{std::cout<<"RELAY R\n";}; c.on_relay_left_off=[]{std::cout<<"RELAY L OFF\n";};
 c.on_restart=[]{std::cout<<"RESTART\n";}; c.on_restart_screen=[]{std::cout<<"SCREEN\n";}; c.on_upload=[]{std::cout<<"UPLOAD\n";};
 auto run=[&](int ms){ for(int i=0;i<ms;i+=10){ t+=10; c.loop(t,k); while(!c.out.empty()){ std::cout<<"CMD "<<c.out.front()<<"\n"; c.out.pop_front(); } } };
 while(std::getline(std::cin,line)){ std::istringstream s(line); std::string a; s>>a; std::string r; int x=0,y=0;
  if(a=="set"){ s>>a; std::getline(s,r); if(!r.empty()) r.erase(0,1); c.set(a,r);} 
  else if(a=="press"){s>>x>>y; c.touch('p',x,y);} else if(a=="drag"){s>>x>>y;c.touch('d',x,y);} else if(a=="up") c.touch('u',0,0);
  else if(a=="tap"){s>>x>>y;c.touch('p',x,y);run(60);c.touch('u',x,y);} 
  else if(a=="btn"){s>>x>>y;c.button(x,y);} else if(a=="local"){s>>x>>y;c.local_left=x;c.local_right=y;}
  else if(a=="clock"){int q[5];for(int&i:q)s>>i;k={true,(uint8_t)q[0],(uint8_t)q[1],(uint8_t)q[2],(uint8_t)q[3],(uint8_t)q[4]};}
  else if(a=="online"){s>>x;c.set_online(x);} else if(a=="ready") c.display_ready(); else if(a=="wait"){s>>x;run(x);continue;}
  run(50); if(a=="shot"){s>>r; std::cout<<"SHOT "<<r<<"\n";} }
}
