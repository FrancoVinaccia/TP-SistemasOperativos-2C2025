#include "include/gestor.h"

int es_directorio(const char *path) {
    struct stat path_stat;
    stat(path, &path_stat);
    return S_ISDIR(path_stat.st_mode);
}

void iniciar_modo_normal(char* ruta_base_files) {
    DIR *dir_base;
    struct dirent *entrada_base;

    // 1. Abrimos /home/utnso/storage/files/
    dir_base = opendir(ruta_base_files);
    if (dir_base == NULL) {
        perror("Error abriendo directorio base");
        return;
    }

    // 2. Iteramos buscando los FILES (RESIDENT_EVIL, initial_file)
    while ((entrada_base = readdir(dir_base)) != NULL) {
        
        // Filtramos: Ignorar "." y ".."
        if (strcmp(entrada_base->d_name, ".") == 0 || strcmp(entrada_base->d_name, "..") == 0)
            continue;

        // Construimos ruta completa para validar si es carpeta
        char* ruta_file = string_from_format("%s/%s", ruta_base_files, entrada_base->d_name);

        // Filtro IMPORTANTE: Solo procesamos si es directorio. 
        // Esto evitará que intente abrir "physical_blocks.bin" como si fuera una carpeta de tags.
        if (es_directorio(ruta_file)) {
            
            // --- ESTAMOS EN UN t_file (Ej: RESIDENT_EVIL) ---
            t_file* nuevo_file = malloc(sizeof(t_file));
            nuevo_file->file = strdup(entrada_base->d_name); 
            nuevo_file->tags = list_create();

            // 3. Iteramos buscando los TAGS dentro del File (0, 1, 1_Remake...)
            DIR *dir_tags = opendir(ruta_file);
            struct dirent *entrada_tag;

            if (dir_tags != NULL) {
                while ((entrada_tag = readdir(dir_tags)) != NULL) {
                    
                    if (strcmp(entrada_tag->d_name, ".") == 0 || strcmp(entrada_tag->d_name, "..") == 0)
                        continue;

                    char* ruta_tag_completa = string_from_format("%s/%s", ruta_file, entrada_tag->d_name);

                    // Verificamos que el tag sea una carpeta (Ej: carpeta "0")
                    if (es_directorio(ruta_tag_completa)) {
                        
                        // --- ESTAMOS EN UN t_tag (Ej: 0) ---
                        t_tag* nuevo_tag = malloc(sizeof(t_tag));
                        nuevo_tag->tag = strdup(entrada_tag->d_name);
                        nuevo_tag->path_tag = strdup(ruta_tag_completa);
                        
                        // Asumimos que logical_blocks está dentro de la carpeta del tag
                        nuevo_tag->path_logical = string_from_format("%s/logical_blocks", ruta_tag_completa);

                        // Ruta para cargar la config
                        char* path_metadata = string_from_format("%s/metadata.config", ruta_tag_completa);

                        // Intentamos cargar la metadata
                        // IMPORTANTE: config_create retorna NULL si no encuentra el archivo,
                        // pero es mejor verificar si existe para evitar logs de error de las commons.
                        FILE* f = fopen(path_metadata, "r");
                        if (f) {
                            fclose(f);
                            nuevo_tag->config = config_create(path_metadata);
                        } else {
                            nuevo_tag->config = NULL;
                        }

                        list_add(nuevo_file->tags, nuevo_tag);
                        free(path_metadata);
                    }
                    free(ruta_tag_completa);
                }
                closedir(dir_tags);
            }

            list_add(lista_files, nuevo_file);
        }
        
        free(ruta_file);
    }
    closedir(dir_base);
}

void logear_metadatos_archivos() {
    printf("\n====================================================\n");
    printf("      ESTADO ACTUAL DEL FILE SYSTEM EN MEMORIA      \n");
    printf("====================================================\n");

    // Función auxiliar para imprimir cada TAG (se usa con list_iterate)
    void _imprimir_tag(void* elemento_tag) {
        t_tag* tag = (t_tag*) elemento_tag;
        
        printf("   └─ TAG: %s\n", tag->tag);
        printf("      ├─ Path Logical: %s\n", tag->path_logical);
        printf("      ├─ Path Tag: %s\n", tag->path_tag);

        if (tag->config != NULL) {
            // AQUI LEEMOS LOS DATOS REALES DEL CONFIG
            // Usamos las keys exactas que mostraste en tu foto (BLOCKS, TAMAÑO, ESTADO)
            
            if (config_has_property(tag->config, "BLOCKS")) {
                char* blocks = config_get_string_value(tag->config, "BLOCKS");
                printf("      ├─ [CFG] BLOCKS: %s\n", blocks);
            } else {
                printf("      ├─ [CFG] BLOCKS: (No encontrado)\n");
            }

            if (config_has_property(tag->config, "TAMAÑO")) {
                int tamanho = config_get_int_value(tag->config, "TAMAÑO");
                printf("      ├─ [CFG] TAMAÑO: %d bytes\n", tamanho);
            }

            if (config_has_property(tag->config, "ESTADO")) {
                char* estado = config_get_string_value(tag->config, "ESTADO");
                printf("      └─ [CFG] ESTADO: %s\n", estado);
            }
        } else {
            printf("      └─ [ERROR] No hay Config cargada.\n");
        }
    }

    // Función auxiliar para imprimir cada FILE (se usa con list_iterate)
    void _imprimir_archivo(void* elemento) {
        t_file* archivo = (t_file*) elemento;
        printf("FILE: %s\n", archivo->file);
        
        // Iteramos sobre la lista de tags de este archivo
        if(!list_is_empty(archivo->tags)){
            list_iterate(archivo->tags, _imprimir_tag);
        } else {
            printf("   (Sin tags)\n");
        }
        printf("----------------------------------------------------\n");
    }

    // Iteramos sobre la lista global
    if (!list_is_empty(lista_files)) {
        list_iterate(lista_files, _imprimir_archivo);
    } else {
        printf("La lista global de archivos está vacía.\n");
    }
    
    printf("====================================================\n");
}