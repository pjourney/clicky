#include "core.h"
#include <cstdlib>
#include <iostream>
#define CHECK(x) do { if (!(x)) { std::cerr << "Check failed: " #x << " line " << __LINE__ << "\n"; return 1; } } while (0)
int main() {
 using namespace core; using namespace std::chrono;
 CHECK(!valid_cps(0) && valid_cps(1) && valid_cps(100) && !valid_cps(101));
 CHECK(valid_key(0x75,0) && !valid_key(0x7B,6) && !valid_key(0x11,0));
 auto base=clock::time_point{}; auto p=period(25);
 CHECK(next_deadline(base,base,p)==base+p);
 CHECK(next_deadline(base,base+p*5,p)==base+p*6);
 for(int n: {1,10,25,50,100}) CHECK(duration_cast<microseconds>(period(n)).count()==1000000/n);
 auto nominal=period(25); auto total=clock::duration::zero();
 for(unsigned jitter=750;jitter<=1250;++jitter) total+=random_interval(25,jitter);
 CHECK(total/501==nominal);
 CHECK(random_interval(25,750)==nominal*3/4);
 CHECK(random_interval(25,1250)==nominal*5/4);
 CHECK(next_random_deadline(base,base,nominal,nominal)==base+nominal);
 CHECK(next_random_deadline(base,base+nominal*2,nominal,nominal)==base+nominal*3);
 CHECK(next_random_deadline(base,base+nominal*3/4,nominal,nominal)==base+nominal*7/4);
 std::cout << "Core scheduling and validation checks passed\n";
}
