FLAGS= -Wall -g

shell: shell.c lista.o historic.o memoria.o procesos.o
	gcc $(FLAGS) shell.c lista.o historic.o memoria.o procesos.o -o shell

historic.o: historic.c historic.h
	gcc -c $(FLAGS) historic.c

lista.o: lista.c lista.h
	gcc -c $(FLAGS) lista.c

memoria.o: memoria.c memoria.h
	gcc -c $(FLAGS) memoria.c

procesos.o: procesos.c procesos.h
	gcc -c $(FLAGS) procesos.c

clean:
	rm *.o shell

run: shell
	./shell

#test: shell
#	 valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes ./shell < test.txt