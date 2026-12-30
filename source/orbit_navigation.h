#pragma once
/* Visual order, from top to bottom. Values match TCH_PRIMARY. */
static inline int orbit_next_page_enabled(int action,int direction,int enabled){
    static const int all[]={7,0,6,1,2,4,10,3};int p[8],n=0;
    for(int i=0;i<8;i++)if(enabled||all[i]!=6)p[n++]=all[i];
    for(int i=0;i<n;i++)if(p[i]==action)return p[(i+direction+n)%n];
    return 7;
}
static inline int orbit_next_page(int action,int direction){return orbit_next_page_enabled(action,direction,0);}
static inline int orbit_filter_move(int index,int dx,int dy){
    int row=(index/2+dy+6)%6;
    return row*2+(dx?1-index%2:index%2);
}
