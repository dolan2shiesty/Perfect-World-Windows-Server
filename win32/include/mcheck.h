#pragma once
/* glibc malloc debugging: not available */
static inline int mtrace(void){return 0;}
static inline int muntrace(void){return 0;}
