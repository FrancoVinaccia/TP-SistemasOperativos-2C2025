#ifndef MANEJO_MEMORIA_H_
#define MANEJO_MEMORIA_H_

extern void* memoria_interna;
extern int TAM_BLOQUE;
extern int frames_desponibles;
extern int frames_totales;
extern int posicion_clock;
extern t_list* lista_frames;
extern t_list* lista_tablas_paginas;

void iniciar_memoria();
void read_mem(char*, char*, int, int);
void write_mem(char*, char*, int, char*);
t_tabla_pagina* buscar_tabla_paginas(char*, char*);
t_tabla_pagina* remplazo_paginas(char*, char*, int);
int asignar_frame_remplazo(t_tabla_pagina*);
int asignar_frame_libre(t_tabla_pagina*);
int obtener_indice_lru();
int obtener_indice_clock_m();
int liberar_en_tabla_pagina(char*, char*, int);
void flush(char*, char*);

#endif //MANEJO_MEMORIA_H_