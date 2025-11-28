#ifndef MANEJO_ARCHIVOS_H_ 
#define MANEJO_ARCHIVOS_H_ 

void iniciar_super(int, int, char*);
void iniciar_fresh_start();
void iniciar_sin_fresh_start();
void resetear_carpetas();
void crear_archivos_bloques();
void crear_initial_file();
void inicializar_bitmap();

void marcar_bloque_en_bitmap(int, int);
void actualizar_block_hash_index(t_config*, char*, int);

int buscar_bloque_libre();

char* leer_bloque_fisico(int);

char* obtener_contenido_pag(char*, char*, int);

#endif //MANEJO_ARCHIVOS_H_