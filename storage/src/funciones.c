#include "include/gestor.h"

int create_file_tag(char* file, char* tag) {
    char path_file[512];
    sprintf(path_file, "%s/files/%s", PUNTO_MONTAJE, file);

    char path_tag[512];
    sprintf(path_tag, "%s/%s", path_file, tag);
    
    mkdir(path_file, 0755);

    if(mkdir(path_tag, 0755) == -1) {
        log_error(LOGGER_STORAGE, "Tag %s existente para el file %s", tag, file);
        return 0;
    }

    char path_config[512];
    sprintf(path_config, "%s/metadata.config", path_tag);
    FILE* config = fopen(path_config, "w");
    if (config == NULL) {
        log_error(LOGGER_STORAGE, "Error al abrir el archivo config");
        return 0;
    }

    fprintf(config , "TAMAÑO=0");
    fprintf(config , "BLOCKS=[]");
    fprintf(config , "ESTADO=WORK_IN_PROGRESS");

    fclose(config);

    char path_logical[512];
    sprintf(path_logical, "%s/logical_blocks", path_tag);
    if(mkdir(path_logical, 0755) == -1) {
        log_error(LOGGER_STORAGE, "Error al crear la carpeta logical_blocks");
        return 0;
    }

    t_file* f = buscar_file(file);
    if(f == null) {
        f = malloc(sizeof(t_file));
        f->file = strdup(file);
        f->tags = list_create();
        list_add(lista_files, f);
    }

    t_tag* t = malloc(sizeof(t_tag));
    t->tag = strdup(tag);
    t->path_tag = strdup(path_tag);
    t->path_logical = strdup(path_logical);
    t->config = iniciar_config(path_config, "METADATA");
    list_add(f->tags, t);

    return 1;
}

int truncate(char* file, char* tag, int tamanio_nuevo) {
    t_file* s_file = buscar_file(file);
    if(s_file == NULL) {
        log_error(LOGGER_STORAGE, "No se encontro la el file %d", file);
    }
    t_tag* s_tag = buscar_tag(s_file->tags, tag);
    if(s_tag == NULL) {
        log_error(LOGGER_STORAGE, "No se encontro la el tag %d", tag);
    }

    char path_block_0[512];
    sprintf(path_block_0, "%s/physical_blocks/block0000.dat", PUNTO_MONTAJE);

    // calcular tamaño actual
    int tamanio_actual = config_get_int_value(s_tag->config, "TAMAÑO");
    
    // calcular la diferencia y ver si se agrandará el tamaño o se achicará 
    int ultimo_bloque = (tamanio_actual / TAM_BLOQUES) - 1;
    if(tamanio_nuevo > tamanio_actual){
        int bloques_extra = (tamanio_nuevo - tamanio_actual) / TAM_BLOQUES;
        return agrandar_file_tag(path_block_0, tag, ultimo_bloque, bloques_extra);
    } else{
        achicar_file_tag()
    }


    return 1;
}

// bloques_extra = cant de bloques que tenes que agregar
int agrandar_file_tag(char* path_block_0, t_tag* tag, int ultimo_bloque, int bloques_extras) {
    for(int i=1; i <= bloques_extras; i++) {
        char path[512];
        sprintf(path, "%s/%06d.dat", tag->path_logical, ultimo_bloque + i);

        FILE* bloque = fopen(path, "wb");
        if (bloque == NULL) {
            log_error(LOGGER_STORAGE, "Error al crear el archivo del bloque");
            return 0;
        }

        if(link(path, path_block_0) == 2) {
            log_error(LOGGER_STORAGE, "Error al crear el link al bloque fisico 0");
            return 0;
        }

        fclose(bloque);
    }

    int tam_ft = (ultimo_bloque + bloques_extras) * TAM_BLOQUES;
    config_set_value(tag->config, "TAMAÑO", tam_ft);

    // TODO
    // char* bloques = config_get_string_value(tag->config, "BLOCKS");
    // Hacemos una copia (strdup).
    // Le quitamos el ] del final.
    // Le concatenamos (strcat) los ,1 que necesitemos.
    // Le volvemos a poner el ].
    // Obtenemos: "[2,3,4,1,1,1]"

    config_save(tag->config);
    return 1;
}

// desde = bloque desde donde tenes que empezar a eliminar
// hasta = bloque final que tenes que eliminar
int achicar_file_tag(char* path_block_0, t_tag* tag int desde, int hasta) {
    
}

t_file* buscar_file(char* file) {
    for(int i=0; i < list_size(lista_files); i++) {
        t_file* ft = list_get(lista_files, i);
        if(strcmp(file, ft->file) == 0) {
            return ft;
        }
    }
    return NULL;
}

t_tag* buscar_tag(t_list* tags, char* tag) {
    for(int i=0; i < list_size(tags); i++) {
        t_tag* ft = list_get(tags, i);
        if(strcmp(tag, ft->tag) == 0) {
            return ft;
        }
    }
    return NULL;
}

