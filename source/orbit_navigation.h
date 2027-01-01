#pragma once
/* Visual order, from top to bottom. Values match TCH_PRIMARY. */
static inline int orbit_next_page_tabs(int action,int direction,int enabled,int launcher){
    static const int all[]={7,0,6,1,2,4,3};int p[7],n=0;
    for(int i=0;i<7;i++)if((enabled||all[i]!=6)&&(launcher||all[i]!=7))p[n++]=all[i];
    for(int i=0;i<n;i++)if(p[i]==action)return p[(i+direction+n)%n];
    return launcher?7:0;
}
static inline int orbit_next_page_enabled(int action,int direction,int enabled){return orbit_next_page_tabs(action,direction,enabled,1);}
static inline int orbit_next_page(int action,int direction){return orbit_next_page_enabled(action,direction,0);}
static inline int orbit_filter_move(int index,int dx,int dy){
    int row=(index/2+dy+6)%6;
    return row*2+(dx?1-index%2:index%2);
}
