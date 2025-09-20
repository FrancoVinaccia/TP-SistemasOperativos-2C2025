#ifndef MANEJO_MEMORIA_H_
#define MANEJO_MEMORIA_H_

extern void* memoria_interna;
extern int TAM_BLOQUE;
extern t_list* lista_paginas;

void iniciar_memoria();
void read_mem(char*, char*, int, int);
void write_mem(char*, char*, int, char*);
void flush(char*, char*);

#endif //MANEJO_MEMORIA_H_