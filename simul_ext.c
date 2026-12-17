/*
	PROYECTO SISTEMAS OPERATIVOS - Simulador de sistema de ficheros tipo ext

	Diego Cebrián García y Cristina Angulo

	Lee particion.bin entero en un array de bytes y procesa los comandos:
	info, bytemaps, dir, rename, imprimir, remove, copy, salir

	Bloques de la particion: 0 superbloque, 1 bytemaps, 2 inodos, 3 directorio,
	4-99 datos. Los inodos guardan el numero absoluto de bloque (bloques[n]).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cabeceras.h"

#define FICHERO "particion.bin"
#define TAM_PARTICION ((MAX_BLOQUES_PARTICION) * SIZE_BLOQUE)	// en cabeceras.h no lleva parentesis

char* leeLineaDinamica(FILE *f);
int  cargarParticion(char* particion);
void guardarParticion(char* particion);
void pasarAMinusculas(char* cadena);
int  comandoValido(char* orden, int nargs);
int  buscaFich(EXT_ENTRADA_DIR* directorio, char* nombre);
void info(EXT_SIMPLE_SUPERBLOCK* sb);
void bytemaps(EXT_BYTE_MAPS* mapas);
void dir(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos);
void renombrar(EXT_ENTRADA_DIR* directorio, char* antiguo, char* nuevo);
void imprimir(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_DATOS* bloques, char* nombre);
void borrar(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_BYTE_MAPS* mapas,
            EXT_SIMPLE_SUPERBLOCK* sb, char* nombre);
void copiar(EXT_ENTRADA_DIR* directorio, EXT_SIMPLE_INODE* inodos, EXT_BYTE_MAPS* mapas,
            EXT_SIMPLE_SUPERBLOCK* sb, EXT_DATOS* bloques, char* origen, char* destino);

int main(){

	char* particion = (char*) malloc(TAM_PARTICION);
	if (particion == NULL){
		printf("ERROR: no hay memoria\n");
		return 1;
	}
	if (!cargarParticion(particion)){
		free(particion);
		return 1;
	}

	// Cada estructura apunta a su bloque dentro del array (no se copia nada)
	EXT_DATOS*             bloques    = (EXT_DATOS*) particion;
	EXT_SIMPLE_SUPERBLOCK* sb         = (EXT_SIMPLE_SUPERBLOCK*) &bloques[0];
	EXT_BYTE_MAPS*         mapas      = (EXT_BYTE_MAPS*) &bloques[1];

	int salir = 0;

	do {
		printf(">> ");
		char* linea = leeLineaDinamica(stdin);
		if (linea == NULL){								// Fin de la entrada: como salir
			guardarParticion(particion);
			break;
		}

		char* orden = strtok(linea, " \t\r");
		char* arg1  = strtok(NULL, " \t\r");
		char* arg2  = strtok(NULL, " \t\r");
		char* extra = strtok(NULL, " \t\r");
		int nargs = (arg1 != NULL) + (arg2 != NULL) + (extra != NULL);

		if (orden != NULL){
			pasarAMinusculas(orden);					// Copy = copy

			if (!comandoValido(orden, nargs))
				printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
			else if (strcmp(orden, "info") == 0)
				info(sb);
			else if (strcmp(orden, "bytemaps") == 0)
				bytemaps(mapas);
			else {
				// rename, remove, copy y salir cambian la particion: se guarda
				if (strcmp(orden, "salir") == 0)
					salir = 1;
				guardarParticion(particion);
			}
		}
		free(linea);

	} while (!salir);

	free(particion);
	return 0;
}

char* leeLineaDinamica(FILE *f){

	int   n      = 0;
	int   letra  = fgetc(f);
	char* cadena = NULL;

	if (letra == EOF) return NULL;

	while (letra != EOF && letra != '\n'){
		cadena = (char*) realloc(cadena, n + 1);
		cadena[n++] = (char)letra;
		letra = fgetc(f);
	}

	cadena = (char*) realloc(cadena, n + 1);
	cadena[n] = '\0';
	return cadena;
}

// Lee particion.bin byte a byte. Devuelve 1 si se ha leido entera
int cargarParticion(char* particion){

	FILE* fd = fopen(FICHERO, "rb");
	if (fd == NULL){
		printf("ERROR: no se puede abrir %s\n", FICHERO);
		return 0;
	}

	int n = 0;
	int letra = getc(fd);
	while (letra != EOF && n < TAM_PARTICION){
		particion[n++] = (char)letra;
		letra = getc(fd);
	}
	fclose(fd);

	if (n != TAM_PARTICION){
		printf("ERROR: %s incompleto (%d bytes)\n", FICHERO, n);
		return 0;
	}
	return 1;
}

// Vuelve a escribir la particion entera en particion.bin
void guardarParticion(char* particion){

	FILE* fd = fopen(FICHERO, "wb");
	if (fd == NULL){
		printf("ERROR: no se puede guardar %s\n", FICHERO);
		return;
	}
	for (int i = 0; i < TAM_PARTICION; i++)
		putc(particion[i], fd);
	fclose(fd);
}

void pasarAMinusculas(char* cadena){

	for (int i = 0; cadena[i] != '\0'; i++)
		if (cadena[i] >= 'A' && cadena[i] <= 'Z')
			cadena[i] = cadena[i] + ('a' - 'A');
}

// Comprueba que el comando existe y lleva el numero de argumentos correcto
int comandoValido(char* orden, int nargs){

	if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
	    strcmp(orden, "dir") == 0  || strcmp(orden, "salir") == 0)
		return nargs == 0;
	if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0)
		return nargs == 1;
	if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0)
		return nargs == 2;
	return 0;
}

void info(EXT_SIMPLE_SUPERBLOCK* sb){

	printf("Bloque %d Bytes\n", sb->s_block_size);
	printf("inodos particion = %d\n", sb->s_inodes_count);
	printf("inodos libres = %d\n", sb->s_free_inodes_count);
	printf("Bloques particion = %d\n", sb->s_blocks_count);
	printf("Bloques libres = %d\n", sb->s_free_blocks_count);
	printf("Primer bloque de datos = %d\n", sb->s_first_data_block);
}

void bytemaps(EXT_BYTE_MAPS* mapas){

	printf("Inodos :");
	for (int i = 0; i < MAX_INODOS; i++)
		printf("%d ", mapas->bmap_inodos[i]);
	printf("\nBloques [0-25] :");
	for (int i = 0; i < 25; i++)
		printf("%d ", mapas->bmap_bloques[i]);
	printf("\n");
}

