#include "include/gestor.h"

void iniciar_super(int tam_fs, int tam_bloque, char* dir) {
    char base_path[256];
    char file_path[256];

    strcpy(base_path, "/home/utnso/");
    strcat(base_path, dir);

    if (mkdir(base_path, 0777) == -1) {
        // Si hubo error, verificamos si fue porque ya existía
        if (errno != EEXIST) {
            perror("Error al crear el directorio de montaje");
            exit(EXIT_FAILURE);
        }
        // Si errno es EEXIST, significa que ya estaba creada, así que seguimos tranquilos.
    }

    strcpy(file_path, base_path);
    strcat(file_path, "/superblock.config");
    
    FILE* super = fopen(file_path, "w");
      if (super == NULL) {
        perror("Error al abrir el archivo super");
        exit(EXIT_FAILURE);
    }

    fprintf(super, "FS_SIZE=%d\n", tam_fs);
    fprintf(super, "BLOCK_SIZE=%d\n", tam_bloque);

    fclose(super);

    printf(GREEN "Superbloque creado en %s\n", file_path);
}

void iniciar_fresh_start() {
    resetear_carpetas();
    crear_archivos_bloques();
    crear_initial_file();
}

void iniciar_sin_fresh_start() {
    char comando[512];

    // Elimina carpetas y archivos
    sprintf(comando, "rm -rf %s/files", PUNTO_MONTAJE);
    system(comando);

    sprintf(comando, "rm -f %s/block_hash_index.config", PUNTO_MONTAJE);
    system(comando);

    sprintf(comando, "rm -f %s/bitmap.bin", PUNTO_MONTAJE);
    system(comando);

    // Crea carpetas en el punto de montaje
    sprintf(comando, "mkdir %s/files", PUNTO_MONTAJE);
    system(comando);

    // Crear archivos en el punto de montaje
    sprintf(comando, "touch %s/block_hash_index.config", PUNTO_MONTAJE);
    system(comando);

    sprintf(comando, "touch %s/bitmap.bin", PUNTO_MONTAJE);
    system(comando);
    
    inicializar_bitmap(); 
    crear_initial_file();
}

void resetear_carpetas() {
    char comando[512];
    
    // Eliminar las carpetas y archivos
    sprintf(comando, "rm -rf %s/physical_blocks", PUNTO_MONTAJE);
    system(comando);
    
    sprintf(comando, "rm -rf %s/files", PUNTO_MONTAJE);
    system(comando);
    
    sprintf(comando, "rm -f %s/block_hash_index.config", PUNTO_MONTAJE);
    system(comando);
    
    sprintf(comando, "rm -f %s/bitmap.bin", PUNTO_MONTAJE);
    system(comando);
    
    // Crear carpetas en el punto de montaje
    sprintf(comando, "mkdir %s/physical_blocks", PUNTO_MONTAJE);
    system(comando);
    
    sprintf(comando, "mkdir %s/files", PUNTO_MONTAJE);
    system(comando);
    
    // Crear archivos en el punto de montaje
    sprintf(comando, "touch %s/block_hash_index.config", PUNTO_MONTAJE);
    system(comando);
    
    sprintf(comando, "touch %s/bitmap.bin", PUNTO_MONTAJE);
    system(comando);
    
    inicializar_bitmap(); 
    
    printf(GREEN "Carpetas y archivos reseteados correctamente en %s\n", PUNTO_MONTAJE);
}

void inicializar_bitmap() {
    char path[256];
    strcpy(path, PUNTO_MONTAJE);
    strcat(path, "/bitmap.bin");

    FILE* bitmap = fopen(path, "wb");
    if (bitmap == NULL) {
        perror("Error al abrir el archivo bitmap");
        exit(EXIT_FAILURE);
    }

    // Inicializar el bitmap con ceros
    int cant_bloques = TAM_FS / TAM_BLOQUES;
    int cant_bytes_bitmap = (cant_bloques + 7) / 8;

    char buffer[cant_bytes_bitmap];
    memset(buffer, 0, cant_bytes_bitmap);

    fwrite(buffer, sizeof(char), cant_bytes_bitmap, bitmap);

    fclose(bitmap);
}

void crear_archivos_bloques() {
    int cant_bloques = TAM_FS / TAM_BLOQUES;

    for(int i = 0; i < cant_bloques; i++) {
        char path[256];
        snprintf(path, sizeof(path), "%s/physical_blocks/block%04d.dat", PUNTO_MONTAJE, i);
        
        FILE* bloque = fopen(path, "wb");
        if (bloque == NULL) {
            perror("Error al crear archivo de bloque");
            exit(EXIT_FAILURE);
        }
        
        // Inicializar el bloque con ceros
        char buffer[TAM_BLOQUES];
        memset(buffer, 0, TAM_BLOQUES);
        fwrite(buffer, sizeof(char), TAM_BLOQUES, bloque);
        
        fclose(bloque);
    }
}

void crear_initial_file() {
    // 1. Crear el directorio para el archivo initial_file
    char file_dir[128];
    sprintf(file_dir, "%s/files/initial_file", PUNTO_MONTAJE);
    if (mkdir(file_dir, 0755) == -1) {
        perror("Error al crear directorio initial_file");
        exit(EXIT_FAILURE);
    }
    
    // 2. Crear el tag BASE
    char tag_dir[256];
    sprintf(tag_dir, "%s/BASE", file_dir);
    if (mkdir(tag_dir, 0755) == -1) {
        perror("Error al crear directorio BASE");
        exit(EXIT_FAILURE);
    }

    char tag_logical[512];
    sprintf(tag_logical, "%s/logical_blocks", tag_dir);
    if (mkdir(tag_logical, 0755) == -1) {
        perror("Error al crear directorio logical_blocks");
        exit(EXIT_FAILURE);
    }
    
    // 3. Crear el archivo de metadatos del tag
    char metadata_path[512];
    strcpy(metadata_path, tag_dir);
    strcat(metadata_path, "/metadata.config");
    
    FILE* metadata = fopen(metadata_path, "w");
    if (metadata == NULL) {
        perror("Error al crear metadata.config");
        exit(EXIT_FAILURE);
    }
    
    fprintf(metadata, "SIZE=1\n");          // 1 bloque lógico
    fprintf(metadata, "BLOCKS=[0]\n");      // Bloque físico 0 asignado
    
    fclose(metadata);
    
    // 4. Llenar el bloque físico 0 con el carácter '0'
    char block_path[256];
    sprintf(block_path, "%s/physical_blocks/block0000.dat", PUNTO_MONTAJE);
    
    FILE* bloque = fopen(block_path, "rb+");
    if (bloque == NULL) {
        perror("Error al abrir bloque físico 0");
        exit(EXIT_FAILURE);
    }
    
    // Llenar con el carácter '0' (ASCII 48)
    char buffer[TAM_BLOQUES];
    memset(buffer, '0', TAM_BLOQUES);
    fwrite(buffer, sizeof(char), TAM_BLOQUES, bloque);
    
    fclose(bloque);
    
    // 5. Marcar el bloque 0 como ocupado en el bitmap
    marcar_bloque_en_bitmap(0, 1);
    char path_hash_index[256];
    sprintf(path_hash_index, "%s/block_hash_index.config", PUNTO_MONTAJE);
    
    // Creamos/Cargamos el config del hash index
    t_config* hash_index_config = config_create(path_hash_index); 
    if(hash_index_config == NULL) {
        perror("Error al crear/abrir block_hash_index.config en initial_file");
        exit(EXIT_FAILURE);
    }

    actualizar_block_hash_index(hash_index_config, buffer, 0); // buffer tiene '000...'
    
    config_save(hash_index_config); // Guardamos el cambio
    config_destroy(hash_index_config);

    // 6. Haces el hard_link del bloque logico 0 al fisico 0
    char path_logical_0[600];
    sprintf(path_logical_0, "%s/%06d.dat", tag_logical, 0);

    if(link(block_path, path_logical_0) == -1) {
        perror("Error al crear el link al bloque fisico 0");
        exit(EXIT_FAILURE);
    }
    
    printf("Initial file creado con tag BASE y bloque físico 0 asignado\n");
}

int buscar_bloque_libre() {
    pthread_mutex_lock(&mutex_bitmap);
    char path[256];
    strcpy(path, PUNTO_MONTAJE);
    strcat(path, "/bitmap.bin");

    FILE* bitmap = fopen(path, "rb"); // "rb" -> read binary
    if (bitmap == NULL) {
        log_error(LOGGER_STORAGE, "Error fatal al abrir bitmap para buscar bloque libre.");
        // Este es un error crítico, no deberíamos continuar
        exit(EXIT_FAILURE); 
    }

    int cant_bloques = TAM_FS / TAM_BLOQUES;
    int cant_bytes_bitmap = (cant_bloques + 7) / 8;

    // Leemos el bitmap entero a memoria para buscar rápido
    unsigned char* buffer = malloc(cant_bytes_bitmap);
    if (buffer == NULL) {
        log_error(LOGGER_STORAGE, "Error al alocar memoria para buffer de bitmap.");
        fclose(bitmap);
        exit(EXIT_FAILURE);
    }

    fread(buffer, sizeof(unsigned char), cant_bytes_bitmap, bitmap);
    fclose(bitmap); // Cerramos el archivo, ya tenemos los datos en RAM.

    // Iteramos por BLOQUE (bit), no por byte
    for (int i = 0; i < cant_bloques; i++) {
        int byte_pos = i / 8;
        int bit_pos = i % 8;

        unsigned char byte_actual = buffer[byte_pos];

        // Verificamos si el bit es 0 (libre)
        // Usamos la misma lógica que tu 'marcar_bloque_en_bitmap'
        bool esta_libre = !(byte_actual & (1 << (7 - bit_pos)));

        if (esta_libre) {
            // ¡Encontramos uno!
            free(buffer); // Liberamos el buffer de lectura

            // Lo marcamos como ocupado (1) usando la función que ya existe
            marcar_bloque_en_bitmap(i, 1);
            pthread_mutex_unlock(&mutex_bitmap);
            // Devolvemos el número de bloque encontrado
            return i;
        }
    }

    // Si salimos del loop, es porque está todo lleno
    free(buffer);
    log_error(LOGGER_STORAGE, "Espacio Insuficiente! No se encontraron bloques libres en el bitmap.");
    pthread_mutex_unlock(&mutex_bitmap);
    return -1; // -1 indica "Espacio Insuficiente"
}

void marcar_bloque_en_bitmap(int numero_bloque, int ocupado) {
    char path[256];
    strcpy(path, PUNTO_MONTAJE);
    strcat(path, "/bitmap.bin");
    
    FILE* bitmap = fopen(path, "r+b");
    if (bitmap == NULL) {
        perror("Error al abrir bitmap");
        exit(EXIT_FAILURE);
    }
    
    int byte_pos = numero_bloque / 8;
    int bit_pos = numero_bloque % 8;
    
    // Leer el byte correspondiente
    fseek(bitmap, byte_pos, SEEK_SET);
    unsigned char byte_actual;
    fread(&byte_actual, sizeof(unsigned char), 1, bitmap);
    
    // Modificar el bit
    if (ocupado) {
        byte_actual |= (1 << (7 - bit_pos));    // Poner bit en 1
    } else {
        byte_actual &= ~(1 << (7 - bit_pos));   // Poner bit en 0
    }
    
    // Escribir el byte modificado
    fseek(bitmap, byte_pos, SEEK_SET);
    fwrite(&byte_actual, sizeof(unsigned char), 1, bitmap);
    
    fclose(bitmap);
}

void actualizar_block_hash_index(t_config* hash_index, char* contenido, int bloque_fisico) {
    // 1. Calcula el hash usando el tamaño de bloque, NO strlen
    char* hash = crypto_md5(contenido, TAM_BLOQUES);

    // 2. Prepara el nombre del bloque
    char bloque_str[32];
    snprintf(bloque_str, sizeof(bloque_str), "block%04d", bloque_fisico);

    // 3. Agrega/actualiza el valor en el t_config (esto NO guarda en disco)
    config_set_value(hash_index, hash, bloque_str);
    
    log_info(LOGGER_STORAGE, "Hash Index (en memoria): Se asocio HASH %s al Bloque %d", hash, bloque_fisico);

    free(hash);
}

char* obtener_contenido_pag(char* file, char* tag, int nro_pag) {
    char path[512];
    sprintf(path, "%s/files/%s/%s/logical_blocks/%06d.dat", PUNTO_MONTAJE, file, tag, nro_pag);

    FILE* archivo = fopen(path, "rb");
    if (archivo == NULL) {
        log_error(LOGGER_STORAGE, "Lectura o Escritura fuera de rango: No se encontró el bloque lógico %d para %s:%s", nro_pag, file, tag);
        return strdup("FUERA_DEL_LIMITE");
    }

    usleep(RETARDO_ACCESO_BLOQUE * 1000); // Simular retardo

    fseek(archivo, 0, SEEK_END);
    long tamaño = ftell(archivo);
    fseek(archivo, 0, SEEK_SET);

    char* contenido = malloc(tamaño + 1);
    fread(contenido, 1, tamaño, archivo);
    contenido[tamaño] = '\0';

    fclose(archivo);
    return contenido;
}

char* leer_bloque_fisico(int nro_bloque_fisico) {
    char path[512];
    sprintf(path, "%s/physical_blocks/block%04d.dat", PUNTO_MONTAJE, nro_bloque_fisico);

    FILE* archivo = fopen(path, "rb");
    if (archivo == NULL) {
        log_error(LOGGER_STORAGE, "COMMIT: Error al leer bloque físico %d desde %s", nro_bloque_fisico, path);
        return NULL;
    }

    // Usamos malloc para reservar memoria para el contenido
    char* contenido = malloc(TAM_BLOQUES);
    if (contenido == NULL) {
        log_error(LOGGER_STORAGE, "COMMIT: Error de malloc al leer bloque físico");
        fclose(archivo);
        return NULL;
    }

    // Aplicamos retardo por acceso a bloque
    usleep(RETARDO_ACCESO_BLOQUE * 1000);
    size_t leido = fread(contenido, 1, TAM_BLOQUES, archivo);

    if (leido < TAM_BLOQUES) {
        log_warning(LOGGER_STORAGE, "COMMIT: Lectura incompleta (leido %zu bytes) del bloque físico %d", leido, nro_bloque_fisico);
    }

    fclose(archivo);
    return contenido;
}