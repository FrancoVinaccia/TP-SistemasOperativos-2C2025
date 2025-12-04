#ifndef MANEJO_MEMORIA_H_
#define MANEJO_MEMORIA_H_

extern void* memoria_interna;
extern int TAM_BLOQUE;
extern int frames_desponibles;
extern int frames_totales;
extern int posicion_clock;
extern t_list* lista_frames;
extern t_list* lista_tablas_paginas;
extern int instante;

void iniciar_memoria();
int read_mem(char*, char*, int, int);
int write_mem(char*, char*, int, char*);
int flush(char*, char*);
int traducir_direccion(char*, char*, int);
int manejar_page_fault(t_tabla_pagina*, int);
int obtener_frame_disponible(t_tabla_pagina*, int);
int ejecutar_reemplazo(t_tabla_pagina*, int);
bool buscar_tabla_y_entrada_por_frame(int, t_tabla_pagina**, t_entrada_tabla_pag**);
void flush_frame(t_frame*, int, int);
t_tabla_pagina* buscar_tabla_paginas(char*, char*);
int liberar_en_tabla_pagina(char*, char*, int);
int obtener_indice_lru();
int obtener_indice_clock_m();
int asignar_instante();

// t_tabla_pagina* remplazo_paginas(char*, char*, int);
// int asignar_frame_remplazo(t_tabla_pagina*);
// int asignar_frame_libre(t_tabla_pagina*);

#endif //MANEJO_MEMORIA_H_