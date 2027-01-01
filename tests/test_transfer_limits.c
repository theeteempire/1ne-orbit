#include "transfer_limits.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    uint64_t n;
    assert(transfer_u63("4294967297",&n) && n==4294967297ULL);
    assert(transfer_u63("19512825216",&n) && n==19512825216ULL);
    assert(transfer_u63("9223372036854775807",&n) && n==INT64_MAX);
    assert(!transfer_u63("9223372036854775808",&n));
    assert(!transfer_u63("-1",&n));assert(!transfer_u63("1a",&n));assert(!transfer_u63("",&n));
    int old=transfer_chart_height(36000000.,false,136);
    assert(old==38&&transfer_chart_height(90000000.,false,136)>old);
    assert(transfer_chart_height(36000000.,false,136)==old);
    assert(transfer_chart_height(900000000.,true,136)==136);
    assert(transfer_chart_height(0,false,136)==0);
    double scale=transfer_chart_scale(0,20000000.,false);
    int first=transfer_chart_scaled(10000000.,scale,154);
    assert(first>0&&transfer_chart_scale(scale,1000000.,false)==scale);
    double higher=transfer_chart_scale(scale,60000000.,false);
    assert(higher>scale&&transfer_chart_scaled(10000000.,higher,154)<first);
    assert(transfer_chart_scaled(60000000.,higher,154)>transfer_chart_scaled(20000000.,higher,154));
    WifiGraph graph={0};
    assert(!wifi_graph_sample(&graph,0,100,100));
    assert(wifi_graph_sample(&graph,36000000,200,100));
    assert(!wifi_graph_sample(&graph,90000000,250,100));
    assert(wifi_graph_sample(&graph,126000000,300,100));
    assert(wifi_graph_at(&graph,0)==36000000.&&wifi_graph_at(&graph,1)==90000000.);
    assert(transfer_chart_height(wifi_graph_at(&graph,0),false,136)==old);
    for(unsigned i=0;i<60;i++)assert(wifi_graph_sample(&graph,126000000+(i+1)*1000,400+i*100,100));
    assert(graph.count==60&&wifi_graph_at(&graph,0)==1000.);
    puts("HTTP 64-bit offset/length checks PASS");return 0;
}
