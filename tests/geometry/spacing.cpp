#include "spacing.h"
#include "page.h"
#include <cassert>
using namespace jubelle::geometry;
int main() {
    // SPEC-034-R-05, R-18, R-20, R-21, R-35
    assert(nearest(5,2)==2 && nearest(7,2)==4);
    assert(rhythmic(2000000000,2000000000)==rhythmic(1,1));
    assert(!rhythmic(0,1) && !rhythmic(1,0));
    assert(rhythmic(1,4)==3584 && rhythmic(1,8,3500,2000)==1792);
    assert(rhythmic(3,8,3500,1500)==4480 && rhythmic(1,6,3500,2000)==2389);
    assert(rhythmic(1,1024,3500,1414,1000)==896);
    assert(rhythmic(1,2,3500,1414,1000)==4608);
    for (int ratio : {1000,1414,2000}) {
        Q old=0;
        for (int i=1; i<=4096; ++i) {
            auto d=rhythmic(i,1536,3500,ratio);
            assert(d && *d>=old);
            old=*d;
        }
    }
    Run runs[]={{0,20,{{-10,30,50,5},{-10,80,50,5}}},{-15,15,{{0,30,40,5}}}};
    assert(grace(runs)==std::vector<Q>({-60,-155}));
    // SPEC-034-R-30, R-31, R-46, R-50 to R-52, R-62
    int springs[]={100,200,0};
    Rod rods[]={{0,2,350},{2,3,20}};
    assert(justify(springs,rods,620)->x==std::vector<Q>({0,200,600,620}));
    assert(justify(springs,rods,620,true)->x==std::vector<Q>({0,100,350,370}));
    assert(justify(springs,rods,300)->overflow && justify(springs,rods,300)->x.back()==370);
    for (int i=370; i<800; ++i) assert(justify(springs,rods,i)->x.back()==i);
    auto candidates=[](std::size_t j){return Fit{true,false,j==5,Q(j)*100};};
    assert(firstFit(0,8,500,1000,1,0,candidates)==4);
    assert(firstFit(0,8,500,1000,5,0,candidates)==5);
    // SPEC-035-R-11, R-23, R-75
    Margin odd{15000,10000,20000,20000},even{20000,11000,20000,20000};
    auto p=page(210000,297000,odd,even,true,FirstPage::left,1,0);
    assert(p && !p->right && p->left==11000 && p->commonWidth==179000);
    assert(page(210000,297000,odd,even,false,FirstPage::left,2,0)->left==15000);
    assert(!page(65000,297000,odd,even,true,FirstPage::byNumber,1,0));
    // SPEC-035-R-42, R-83
    Contour ink[]={{10,20},{25,0}};
    Between items[]={{0,-5,4,1,3}};
    assert(staffGap(20,2,ink,{})==32);
    assert(staffGap(20,2,ink,items)==51);
    End ends[]={{50,false,false},{70,false,true},{90,true,false}};
    assert(pageBreak(ends,2,60,true)==1 && pageBreak(ends,2,50,true)==0);
    assert(pageBreak(ends,2,50,false)==1 && pageBreak(ends,0,50,true)==2);
}
