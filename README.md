# enseash – TP Programmation système

Binôme : Sako Djakaridja – Naeem Sufiane - 2G1 TP6

Micro shell en C qui lance des commandes et affiche leur code de retour.

Compilation :
```
gcc -Wall -Wextra -o enseash enseash_qX.c
./enseash
```

## Q1 – Message d'accueil
On affiche le message de bienvenue et le prompt avec `write()` (pas de `printf`, comme demandé).

## Q2 – Exécuter une commande
On lit la commande avec `read()`, puis on fait un `fork()`.
Le fils lance la commande avec `execvp()`, le père attend la fin avec `waitpid()`, puis on réaffiche le prompt.
Le `fork()` est obligatoire, sinon `exec` remplacerait notre shell.

## Q3 – Quitter le shell
Le shell s'arrête avec la commande `exit` ou avec `Ctrl+D` (`read()` renvoie 0). Il affiche alors `Bye bye...`.

## Q4 – Code de retour dans le prompt
Après `waitpid()`, on regarde comment le programme s'est terminé :
- fin normale : on affiche le code de retour, ex. `enseash [exit:0] %`
- tué par un signal : on affiche le numéro du signal, ex. `enseash [sign:9] %`

## Q5 – Temps d'exécution
On appelle `clock_gettime(CLOCK_MONOTONIC)` avant le `fork()` et après le `waitpid()`. La différence donne la durée de la commande en ms, ex. `enseash [exit:0|10ms] %`.
On utilise `CLOCK_MONOTONIC` car elle ne change pas si on modifie l'heure du système.

## Q6 – Commandes avec arguments
On découpe la ligne en mots : chaque espace est remplacé par `'\0'` et on garde l'adresse du début de chaque mot dans un tableau `argv` terminé par `NULL`.
Ex. `ls -l /tmp` devient `{"ls", "-l", "/tmp", NULL}`. On lance ensuite `execvp(argv[0], argv)`.
