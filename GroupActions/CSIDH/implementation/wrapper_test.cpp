
#include <iostream>
#include "group_wrapper.hpp"

int main(){
    CSIDHContext ctx;

    GroupElement g = GroupElement::sample();
    GroupElement h = GroupElement::sample();
    GroupElement gh = g.compose(h);
    GroupElement g_inv = g.inverse();
    
    Curve E0 = base_curve();
    Curve E1 = act(g, E0);
    Curve E2 = act(h, E1);
    Curve E3 = act(gh, E0);

    std::cout << "wrapper test done\n";
    return 0;
}