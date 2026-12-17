# enseash – TP Programmation système

Binôme : Sako Djakaridja – Naeem Sufiane - 2G1 TP6

Micro shell en C qui lance des commandes et affiche leur code de retour.

Dans ce README pour chaque question, on explique **ce qu'on a codé**, avec un lien vers le code.

## Compiler et lancer

Chaque question a son propre fichier (`enseash_q1.c`, `enseash_q2.c`, …). Chaque fichier reprend le précédent et ajoute une fonctionnalité.
N est le numéro de la question
```
gcc -Wall -Wextra -o enseash enseash_qN.c
./enseash
```
## Q1 – Afficher un message d'accueil

**Ce qu'on fait :** au lancement, le shell affiche le message de bienvenue puis le prompt `enseash % `.

**Comment :** on a écrit une petite fonction [`write_all()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q1.c#L10-L21) qui appelle `write()` jusqu'à ce que tout le message soit écrit.

Code : [`enseash_q1.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q1.c)

---

## Q2 – Exécuter une commande

**Ce qu'on fait :** une boucle REPL (Read – Eval – Print Loop) :
1. afficher le prompt,
2. **lire** la commande tapée ([`read()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q2.c#L59)),
3. enlever le `\n` final avec [`trim_newline()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q2.c#L27-L32),
4. **exécuter** la commande avec [`run_simple_command()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q2.c#L34-L49),
5. recommencer.

**Comment on exécute :**
- `fork()` crée une copie du shell (le **fils**).
- Le fils appelle `execvp()` : il est remplacé par la commande (ex. `ls`).
- Le **père** (notre shell) attend la fin du fils avec `waitpid()`, puis réaffiche le prompt.

Code : [`enseash_q2.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q2.c)

---

## Q3 – Quitter le shell

**Ce qu'on fait :** le shell s'arrête et affiche `Bye bye...` dans deux cas :
- la commande `exit`, testée avec [`is_exit_command()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q3.c#L36-L38) (`strncmp`),
- `Ctrl+D` : `read()` [renvoie 0](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q3.c#L66), ce qui veut dire « fin de fichier ».

Code : [`enseash_q3.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q3.c)

---

## Q4 – Afficher le code de retour ou le signal

**Ce qu'on fait :** le prompt indique comment la commande précédente s'est terminée :
```
enseash [exit:0] %     -> terminée normalement, code 0
enseash [sign:9] %     -> tuée par le signal 9
```

**Comment :** `waitpid()` remplit une variable `status`. On l'analyse avec des macros ([voir le code](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q4.c#L72-L80)) :
- `WIFEXITED(status)` → fin normale, code avec `WEXITSTATUS(status)`,
- `WIFSIGNALED(status)` → tué par un signal, numéro avec `WTERMSIG(status)`.

Un `enum` retient le type de fin, et [`format_prompt()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q4.c#L48-L56) construit le prompt.

Code : [`enseash_q4.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q4.c)

---

## Q5 – Mesurer le temps d'exécution

**Ce qu'on fait :** le prompt affiche aussi la durée : `enseash [exit:0|10ms] %`.

**Comment :**
- on lit l'heure avec `clock_gettime(CLOCK_MONOTONIC)` [avant le `fork()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q5.c#L73-L76),
- on la relit [après le `waitpid()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q5.c#L91-L92),
- [`elapsed_ms()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q5.c#L52-L57) calcule la différence en millisecondes (secondes × 1000 + nanosecondes / 1 000 000).

`CLOCK_MONOTONIC` est une horloge qui ne change pas si on modifie l'heure du système.

Code : [`enseash_q5.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q5.c)

---

## Q6 – Commandes avec arguments

**Ce qu'on fait :** on peut maintenant taper `ls -l`, `echo hello world`, `sleep 2`…

**Comment :** [`parse_args()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q6.c#L54-L64) découpe la ligne en mots avec `strtok`, en utilisant l'espace et la tabulation comme séparateurs. Les mots sont rangés dans un tableau `argv` terminé par `NULL` :

```
"ls -l /tmp"  ->  argv = { "ls", "-l", "/tmp", NULL }
```

Puis le fils lance [`execvp(argv[0], argv)`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q6.c#L104).

Code : [`enseash_q6.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q6.c)

---

## Q7 – Redirections `<` et `>`

**Ce qu'on fait :** on peut écrire la sortie d'une commande dans un fichier, ou lire son entrée depuis un fichier :
```
ls > filelist.txt       -> le résultat de ls est écrit dans filelist.txt
wc -l < filelist.txt    -> wc lit filelist.txt au lieu du clavier
```

**Comment :** [`setup_redirections()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q7.c#L70-L110) parcourt les mots de la commande :
- `<` : on [ouvre le fichier en lecture](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q7.c#L79), puis [`dup2(fd, STDIN_FILENO)`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q7.c#L83) le met à la place de l'entrée standard,
- `>` : on [ouvre le fichier en écriture](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q7.c#L93) (créé s'il n'existe pas, vidé s'il existe), puis `dup2(fd, STDOUT_FILENO)` le met à la place de la sortie standard,
- `<`, `>` et le nom du fichier sont retirés de `argv` : `ls > f.txt` devient `{"ls", NULL}`.

Les redirections sont faites [dans le fils, juste avant `execvp`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q7.c#L149-L156), pour que seul la commande soit redirigée et pas notre shell.

Code : [`enseash_q7.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q7.c)

## Q8 – Pipe `|`

**Ce qu'on fait :** `ls | wc -l` envoie la sortie de `ls` dans l'entrée de `wc`.

**Comment :** `split_pipeline()` coupe la ligne au niveau du `|`. `run_pipeline()` crée un tube avec `pipe()`, puis lance deux fils : le premier branche sa sortie sur le tube (`dup2` sur `STDOUT`), le second branche son entrée sur le tube (`dup2` sur `STDIN`). Le père ferme les deux bouts du tube et attend les deux fils. Le prompt affiche le code de retour de la commande de droite.

Code : [`enseash_q8.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q8.c)
