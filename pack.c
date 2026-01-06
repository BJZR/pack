/* pack.c - Empaquetador y compresor ultraminimalista */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <stdint.h>

#define MAX_PATH 512
#define CHUNK_SIZE 4096
#define MAGIC "PACK"
#define VERSION 1

typedef struct {
    char path[MAX_PATH];
    uint32_t size;
    uint32_t offset;
} FileEntry;

static void die(const char *msg) {
    fprintf(stderr, "error: %s\n", msg);
    exit(1);
}

static void write_u32(FILE *f, uint32_t val) {
    fwrite(&val, sizeof(uint32_t), 1, f);
}

static uint32_t read_u32(FILE *f) {
    uint32_t val;
    fread(&val, sizeof(uint32_t), 1, f);
    return val;
}

static void compress_rle(FILE *in, FILE *out, uint32_t *out_size) {
    unsigned char buf[CHUNK_SIZE];
    unsigned char run_buf[CHUNK_SIZE];
    *out_size = 0;
    
    while (1) {
        size_t n = fread(buf, 1, CHUNK_SIZE, in);
        if (n == 0) break;
        
        size_t i = 0;
        while (i < n) {
            unsigned char byte = buf[i];
            size_t count = 1;
            
            while (i + count < n && buf[i + count] == byte && count < 255) {
                count++;
            }
            
            if (count >= 3) {
                run_buf[0] = 0xFF;
                run_buf[1] = count;
                run_buf[2] = byte;
                fwrite(run_buf, 1, 3, out);
                *out_size += 3;
                i += count;
            } else {
                fwrite(&byte, 1, 1, out);
                (*out_size)++;
                i++;
            }
        }
    }
}

static void decompress_rle(FILE *in, FILE *out, uint32_t compressed_size) {
    unsigned char buf[CHUNK_SIZE];
    uint32_t read = 0;
    
    while (read < compressed_size) {
        unsigned char byte;
        if (fread(&byte, 1, 1, in) != 1) break;
        read++;
        
        if (byte == 0xFF && read + 1 < compressed_size) {
            unsigned char count;
            unsigned char val;
            fread(&count, 1, 1, in);
            fread(&val, 1, 1, in);
            read += 2;
            
            for (int i = 0; i < count; i++) {
                fwrite(&val, 1, 1, out);
            }
        } else {
            fwrite(&byte, 1, 1, out);
        }
    }
}

static void add_file_to_pack(FILE *pack, const char *path, long *current_offset) {
    FILE *f = fopen(path, "rb");
    if (!f) return;
    
    fseek(f, 0, SEEK_END);
    uint32_t size = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    uint32_t compressed_size;
    long data_start = ftell(pack);
    compress_rle(f, pack, &compressed_size);
    fclose(f);
    
    printf("  + %s (%u -> %u bytes, %.1f%%)\n", 
           path, size, compressed_size,
           size > 0 ? (100.0 * compressed_size / size) : 0);
}

static void add_dir_recursive(FILE *pack, FILE *index, const char *base, const char *dir, int *count) {
    char path[MAX_PATH];
    snprintf(path, MAX_PATH, "%s%s%s", base, base[0] ? "/" : "", dir);
    
    DIR *d = opendir(path[0] ? path : ".");
    if (!d) return;
    
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        
        char full[MAX_PATH];
        snprintf(full, MAX_PATH, "%s/%s", path[0] ? path : ".", e->d_name);
        
        char rel[MAX_PATH];
        snprintf(rel, MAX_PATH, "%s%s%s", dir, dir[0] ? "/" : "", e->d_name);
        
        struct stat st;
        if (stat(full, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                add_dir_recursive(pack, index, base, rel, count);
            } else {
                FILE *f = fopen(full, "rb");
                if (!f) continue;
                
                fseek(f, 0, SEEK_END);
                uint32_t size = ftell(f);
                fseek(f, 0, SEEK_SET);
                
                uint32_t offset = ftell(pack);
                uint32_t compressed_size;
                compress_rle(f, pack, &compressed_size);
                fclose(f);
                
                uint32_t path_len = strlen(rel);
                fwrite(&path_len, sizeof(uint32_t), 1, index);
                fwrite(rel, 1, path_len, index);
                fwrite(&size, sizeof(uint32_t), 1, index);
                fwrite(&compressed_size, sizeof(uint32_t), 1, index);
                fwrite(&offset, sizeof(uint32_t), 1, index);
                
                printf("  + %s (%u -> %u bytes)\n", rel, size, compressed_size);
                (*count)++;
            }
        }
    }
    closedir(d);
}

static void cmd_create(const char *archive, const char *dir) {
    FILE *index_tmp = tmpfile();
    if (!index_tmp) die("no se pudo crear archivo temporal");
    
    FILE *data_tmp = tmpfile();
    if (!data_tmp) die("no se pudo crear archivo temporal");
    
    printf("Empaquetando %s...\n", dir ? dir : "directorio actual");
    
    int count = 0;
    add_dir_recursive(data_tmp, index_tmp, dir ? dir : "", "", &count);
    
    FILE *out = fopen(archive, "wb");
    if (!out) die("no se pudo crear archivo");
    
    fwrite(MAGIC, 1, 4, out);
    write_u32(out, VERSION);
    write_u32(out, count);
    
    fseek(index_tmp, 0, SEEK_SET);
    char buf[CHUNK_SIZE];
    size_t n;
    while ((n = fread(buf, 1, CHUNK_SIZE, index_tmp)) > 0) {
        fwrite(buf, 1, n, out);
    }
    
    fseek(data_tmp, 0, SEEK_SET);
    while ((n = fread(buf, 1, CHUNK_SIZE, data_tmp)) > 0) {
        fwrite(buf, 1, n, out);
    }
    
    fclose(out);
    fclose(index_tmp);
    fclose(data_tmp);
    
    struct stat st;
    stat(archive, &st);
    printf("\n✓ %d archivos empaquetados en %s (%.2f KB)\n", 
           count, archive, st.st_size / 1024.0);
}

static void cmd_extract(const char *archive) {
    FILE *f = fopen(archive, "rb");
    if (!f) die("no se pudo abrir archivo");
    
    char magic[4];
    fread(magic, 1, 4, f);
    if (memcmp(magic, MAGIC, 4) != 0) die("formato inválido");
    
    uint32_t version = read_u32(f);
    uint32_t count = read_u32(f);
    
    printf("Extrayendo %u archivos...\n", count);
    
    FileEntry entries[1024];
    for (uint32_t i = 0; i < count && i < 1024; i++) {
        uint32_t path_len = read_u32(f);
        fread(entries[i].path, 1, path_len, f);
        entries[i].path[path_len] = '\0';
        
        read_u32(f);
        entries[i].size = read_u32(f);
        entries[i].offset = read_u32(f);
    }
    
    long data_start = ftell(f);
    
    for (uint32_t i = 0; i < count && i < 1024; i++) {
        char *last_slash = strrchr(entries[i].path, '/');
        if (last_slash) {
            *last_slash = '\0';
            char cmd[MAX_PATH + 20];
            snprintf(cmd, sizeof(cmd), "mkdir -p %s", entries[i].path);
            system(cmd);
            *last_slash = '/';
        }
        
        fseek(f, data_start + entries[i].offset, SEEK_SET);
        
        FILE *out = fopen(entries[i].path, "wb");
        if (out) {
            decompress_rle(f, out, entries[i].size);
            fclose(out);
            printf("  ✓ %s\n", entries[i].path);
        }
    }
    
    fclose(f);
    printf("\n✓ Extracción completa\n");
}

static void cmd_list(const char *archive) {
    FILE *f = fopen(archive, "rb");
    if (!f) die("no se pudo abrir archivo");
    
    char magic[4];
    fread(magic, 1, 4, f);
    if (memcmp(magic, MAGIC, 4) != 0) die("formato inválido");
    
    uint32_t version = read_u32(f);
    uint32_t count = read_u32(f);
    
    printf("Contenido de %s:\n\n", archive);
    
    uint32_t total_original = 0;
    uint32_t total_compressed = 0;
    
    for (uint32_t i = 0; i < count; i++) {
        uint32_t path_len = read_u32(f);
        char path[MAX_PATH];
        fread(path, 1, path_len, f);
        path[path_len] = '\0';
        
        uint32_t orig_size = read_u32(f);
        uint32_t comp_size = read_u32(f);
        uint32_t offset = read_u32(f);
        
        total_original += orig_size;
        total_compressed += comp_size;
        
        printf("  %s (%u -> %u bytes, %.1f%%)\n", 
               path, orig_size, comp_size,
               orig_size > 0 ? (100.0 * comp_size / orig_size) : 0);
    }
    
    fclose(f);
    
    printf("\nTotal: %u archivos, %.2f KB -> %.2f KB (%.1f%%)\n",
           count, 
           total_original / 1024.0,
           total_compressed / 1024.0,
           total_original > 0 ? (100.0 * total_compressed / total_original) : 0);
}

static void usage(void) {
    printf("pack - empaquetador y compresor\n\n");
    printf("Uso:\n");
    printf("  pack create <archivo.pack> [directorio]  - crear paquete\n");
    printf("  pack extract <archivo.pack>              - extraer paquete\n");
    printf("  pack list <archivo.pack>                 - listar contenido\n");
    exit(0);
}

int main(int argc, char **argv) {
    if (argc < 3) usage();
    
    const char *cmd = argv[1];
    const char *archive = argv[2];
    
    if (strcmp(cmd, "create") == 0) {
        const char *dir = argc > 3 ? argv[3] : NULL;
        cmd_create(archive, dir);
    } else if (strcmp(cmd, "extract") == 0) {
        cmd_extract(archive);
    } else if (strcmp(cmd, "list") == 0) {
        cmd_list(archive);
    } else {
        usage();
    }
    
    return 0;
}