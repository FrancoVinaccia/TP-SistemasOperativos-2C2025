#ifndef CICLO_INSTRUCCION_H_
#define CICLO_INSTRUCCION_H_

extern bool fin_query;
extern int query_ejecutandose;

void ejecutar_ciclo_instruccion(t_query*);
t_instruccion* query_interpreter(t_query*);
t_inst string_to_inst(char*);
bool check_interrupt(uint32_t, int);
void execute(t_query*, t_instruccion*);
void manejar_fin_inst(t_query*, t_instruccion*);
void loguear_y_sumar_pc(t_query*, t_instruccion*);
void liberar_instruccion(t_instruccion*);


#endif //CICLO_INSTRUCCION_H_