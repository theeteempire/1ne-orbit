#pragma once
/* Visual order, from top to bottom. Values match TCH_PRIMARY. */
static inline int orbit_next_page(int action,int direction){
    static const int pages[]={0,1,2,4,10,3};
    for(int i=0;i<6;i++)if(pages[i]==action)return pages[(i+direction+6)%6];
    return 0;
}
static inline int orbit_filter_move(int index,int dx,int dy){
    int row=(index/2+dy+6)%6;
    return row*2+(dx?1-index%2:index%2);
}

static inline int orbit_next_page_enabled(int action,int direction,int enabled){if(!enabled)return orbit_next_page(action,direction);static const int p[]={0,6,1,2,4,10,3};for(int i=0;i<7;i++)if(p[i]==action)return p[(i+direction+7)%7];return 0;}
