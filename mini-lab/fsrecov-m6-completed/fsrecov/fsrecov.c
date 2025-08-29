#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include "fat32.h"

struct fat32hdr *hdr;
u32 disk_size = 0;
u32 tot_lfn = 0;

void *mmap_disk(const char *filename){
    // printf("Recovering from %s\n", filename);

    int fd = open(filename, O_RDWR);
    off_t filesize = lseek(fd, 0, SEEK_END);
    disk_size = filesize;

    struct fat32hdr *hdr = mmap(NULL, filesize, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
    close(fd);

    assert(hdr->Signature_word == 0xaa55);
    // printf("OEM-ID \"%s\", ", hdr->BS_OEMName);
    // printf("sectors/cluster %d, ", hdr->BPB_SecPerClus);
    // printf("sectors %d, ", hdr->BPB_TotSec32);
    // printf("sectors %d, ", hdr->BPB_TotSec32);
    // printf("sectors/FAT %d, ", hdr->BPB_FATSz32);
    // printf("serial number 0x%x\n", hdr->BS_VolID);

    return hdr;
}

u32 next_cluster(int n) {
    // RTFM: Sec 4.1

    u32 off = hdr->BPB_RsvdSecCnt * hdr->BPB_BytsPerSec;
    u32 *fat = (u32 *)((u8 *)hdr + off);
    return fat[n];
}

void *cluster_to_sec(int n) {
    // RTFM: Sec 3.5 and 4 (TRICKY)
    // Don't copy code. Write your own.

    u32 DataSec = hdr->BPB_RsvdSecCnt + hdr->BPB_NumFATs * hdr->BPB_FATSz32;
    DataSec += (n - 2) * hdr->BPB_SecPerClus;
    return ((char *)hdr) + DataSec * hdr->BPB_BytsPerSec;
}

void get_filename(struct fat32dent *dent, char *buf) {
    int len = 0;
    for (int i = 0; i < sizeof(dent->DIR_Name); i++) {
        if (dent->DIR_Name[i] != ' ') {
            if(dent->DIR_Name[i] < 32 || dent->DIR_Name[i] > 126){
                buf[len] = '\0';
                return;
            }

            if (i == 8)
                buf[len++] = '.';
            buf[len++] = dent->DIR_Name[i];
        }
    }

    // buf[len-3] = 'b';
    // buf[len-2] = 'm';
    // buf[len-1] = 'p';
    buf[len] = '\0';
}

void get_long_filename(struct fat32dent *dent, char *buf) {
    int len = 0; 

    struct fat32lfn *lfn = (struct fat32lfn *)(dent);

    while(1){
        lfn--;

        for (int i = 0; i < 5; i++) {
            int tmp = (char)lfn->LDIR_Name1[i];
            if(tmp < 32 || tmp > 126){
                buf[len] = '\0';
                return;
            }
            buf[len++] = (char)lfn->LDIR_Name1[i];
        }
        for (int i = 0; i < 6; i++) {
            int tmp = (char)lfn->LDIR_Name2[i];
            if(tmp < 32 || tmp > 126){
                buf[len] = '\0';
                return;
            }
            buf[len++] = (char)lfn->LDIR_Name2[i];
        }
        for (int i = 0; i < 2; i++) {
            int tmp = (char)lfn->LDIR_Name3[i];
            if(tmp < 32 || tmp > 126){
                buf[len] = '\0';
                return;
            }
            buf[len++] = (char)lfn->LDIR_Name3[i];
        }

        if((lfn->LDIR_Ord & 0x40) || len > 100) break;
    }

    buf[len] = '\0';

}

void dfs_scan(u32 clusId, int depth) {
    // RTFM: Sec 6
    int ndents = hdr->BPB_BytsPerSec * hdr->BPB_SecPerClus / sizeof(struct fat32dent);

    for (; clusId < CLUS_INVALID; clusId = next_cluster(clusId))
        for (int d = 0; d < ndents; d++) {
            // 遍历cluster
            struct fat32dent *dent = (struct fat32dent *)cluster_to_sec(clusId) + d;
            // printf("UUU 0x%08x\n", dent->DIR_Attr);
            if (dent->DIR_Name[0] == 0x00 ||
                dent->DIR_Name[0] == 0xe5 ||
                dent->DIR_Attr & ATTR_HIDDEN)
                continue;

            char fname[64] = "Err";
            if (((dent - 1)->DIR_Attr & 0xF) == ATTR_LONG_NAME) {
                get_long_filename(dent, fname);
            } else {
                get_filename(dent, fname);
            }

            for (int i = 0; i < 4 * depth; i++)
                putchar(' ');
            printf("[%-24s] %6.1lf KiB    ", fname, dent->DIR_FileSize / 1024.0);

            u32 dataClus = dent->DIR_FstClusLO | (dent->DIR_FstClusHI << 16);
            if (dent->DIR_Attr & ATTR_DIRECTORY) {
                printf("\n");
                if (dent->DIR_Name[0] != '.') {
                    dfs_scan(dataClus, depth + 1);
                }
            } else {
                int c = 4;
                for (; (c--) && dataClus < CLUS_INVALID; dataClus = next_cluster(dataClus))
                    printf("#%-8d ", dataClus);
                printf("\n");
            }
        }
}

void classify_clusters(){
    u32 ndents = hdr->BPB_BytsPerSec * hdr->BPB_SecPerClus / sizeof(struct fat32dent);

    u32 data_sectors = hdr->BPB_TotSec32 - (hdr->BPB_RsvdSecCnt + (hdr->BPB_NumFATs * hdr->BPB_FATSz32));
    u32 total_clusters = (data_sectors) / hdr->BPB_SecPerClus;
    u32 max_cluster_id = total_clusters + 1;

    for (u32 clusId = 2; clusId <= max_cluster_id; clusId++){
        struct fat32dent *base = (struct fat32dent *)cluster_to_sec(clusId);
        for (int d = 0; d < ndents; d++) {
            struct fat32dent *dent = base + d;
            struct fat32lfn* lfn = (struct fat32lfn*) dent;

            if (dent->DIR_Name[0] == 0x00)
                break;

            if (dent->DIR_Name[0] == 0xe5)
                continue;

            // if(dent->DIR_NTRes == 0 && dent->DIR_Attr == 0x20){
            //     tot_lfn++;
            //     char filename[128];
            //     get_filename(dent, filename);
            //     printf("d60e7d3d2b47d19418af5b0ba52406b86ec6ef83 %s\n", filename);
            //     fflush(stdout);
            // }
            // continue;



            if(lfn->LDIR_Attr == 0x0F && lfn->LDIR_Type == 0 && lfn->LDIR_FstClusLO == 0){
                tot_lfn++;

                while(lfn->LDIR_Chksum == (lfn + 1)->LDIR_Chksum){
                    lfn++;
                    d++;
                }
                char filename[128];
                get_long_filename((struct fat32dent*)lfn + 1, filename);
                printf("d60e7d3d2b47d19418af5b0ba52406b86ec6ef83 %s\n", filename);
                fflush(stdout);
            }
        }
    }
}

int main(int argc, char *argv[]) {
    hdr = mmap_disk(argv[1]);

    classify_clusters();
    // dfs_scan(hdr->BPB_RootClus, 0);

    // 179
    // printf("Tot lfn: %d\n", tot_lfn);
    // printf("%d\n", '.');

    return 0;
}

