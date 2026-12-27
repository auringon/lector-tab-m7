#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <stddef.h>
typedef int ion_user_handle_t;
struct ion_allocation_data{size_t len;size_t align;unsigned int heap_id_mask;unsigned int flags;ion_user_handle_t handle;};
struct ion_fd_data{ion_user_handle_t handle;int fd;};
struct ion_handle_data{ion_user_handle_t handle;};
#define ION_IOC_MAGIC 'I'
#define ION_IOC_ALLOC _IOWR(ION_IOC_MAGIC,0,struct ion_allocation_data)
#define ION_IOC_FREE _IOWR(ION_IOC_MAGIC,1,struct ion_handle_data)
#define ION_IOC_MAP _IOWR(ION_IOC_MAGIC,2,struct ion_fd_data)
#define ION_IOC_SHARE _IOWR(ION_IOC_MAGIC,4,struct ion_fd_data)
#define ION_IOC_IMPORT _IOWR(ION_IOC_MAGIC,5,struct ion_fd_data)
int ion_open(){return open("/dev/ion",O_RDONLY|O_CLOEXEC);}
int ion_close(int fd){return close(fd);}
int ion_alloc(int fd,size_t len,size_t align,unsigned h,unsigned f,ion_user_handle_t*o){struct ion_allocation_data d={len,align,h,f,0};int r=ioctl(fd,ION_IOC_ALLOC,&d);if(r<0)return r;*o=d.handle;return 0;}
int ion_free(int fd,ion_user_handle_t h){struct ion_handle_data d={h};return ioctl(fd,ION_IOC_FREE,&d);}
int ion_share(int fd,ion_user_handle_t h,int*s){struct ion_fd_data d={h,0};int r=ioctl(fd,ION_IOC_SHARE,&d);if(r<0)return r;*s=d.fd;return 0;}
int ion_import(int fd,int s,ion_user_handle_t*h){struct ion_fd_data d={0,s};int r=ioctl(fd,ION_IOC_IMPORT,&d);if(r<0)return r;*h=d.handle;return 0;}
int ion_map(int fd,ion_user_handle_t h,size_t len,int prot,int flags,off_t off,unsigned char**p,int*mfd){struct ion_fd_data d={h,0};if(ioctl(fd,ION_IOC_MAP,&d)<0)return -1;*mfd=d.fd;void*q=mmap(0,len,prot,flags,d.fd,off);if(q==MAP_FAILED)return -1;*p=q;return 0;}
