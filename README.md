# enseash – TP Programmation système

Binôme : Sako Djakaridja – Naeem Sufiane - 2G1 TP6

Micro shell en C qui lance des commandes et affiche leur code de retour.

Dans ce README pour chaque question, on explique **ce qu'on a codé**, **pourquoi**, avec un lien vers le code.

## Compiler et lancer

Chaque question a son propre fichier (`enseash_q1.c`, `enseash_q2.c`, …). Chaque fichier reprend le précédent et ajoute une fonctionnalité.

```
gcc -Wall -Wextra -o enseash enseash_q6.c
./enseash
```
## Q1 – Afficher un message d'accueil

**Ce qu'on fait :** au lancement, le shell affiche le message de bienvenue puis le prompt `enseash % `.

**Comment :** on a écrit une petite fonction [`write_all()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q1.c#L10-L21) qui appelle `write()` jusqu'à ce que tout le message soit écrit.

**Pourquoi une boucle ?** `write()` peut écrire moins d'octets que demandé. La boucle garantit que tout le texte s'affiche.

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

**Pourquoi `fork()` ?** `exec` remplace le programme qui l'appelle. Sans `fork`, notre shell serait remplacé par `ls` et s'arrêterait après.

**Et si la commande n'existe pas ?** `execvp` échoue et revient. Le fils fait alors `_exit()` pour ne pas continuer à tourner comme un deuxième shell.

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
- on lit l'heure [avant le `fork()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q5.c#L77),
- on la relit [après le `waitpid()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q5.c#L95-L96),
- [`elapsed_time_ms()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q5.c#L56-L59) calcule la différence en millisecondes (secondes × 1000 + nanosecondes / 1 000 000).

**Pourquoi `CLOCK_MONOTONIC` ?** Cette horloge avance toujours, même si on change l'heure de l'ordinateur. Avec l'heure « réelle », on pourrait obtenir une durée fausse ou négative.

Code : [`enseash_q5.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q5.c)

---

## Q6 – Commandes avec arguments

**Ce qu'on fait :** on peut maintenant taper `ls -l`, `echo hello world`, `sleep 2`…

**Le problème :** avant, `ls -l` était vu comme un seul programme nommé `"ls -l"`, qui n'existe pas.

**Comment :** [`parse_arguments()`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q6.c#L61-L84) découpe la ligne en mots :
- chaque espace est remplacé par `'\0'` (fin de chaîne),
- on garde l'adresse du début de chaque mot dans un tableau `argv`,
- le tableau se termine par `NULL`.

```
"ls -l /tmp"  ->  argv = { "ls", "-l", "/tmp", NULL }
```

Puis le fils lance [`execvp(argv[0], argv)`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q6.c#L118).

**Pourquoi `NULL` à la fin ?** `execvp` ne connaît pas la taille du tableau : c'est le `NULL` qui lui dit où s'arrêter. C'est pour ça qu'on garde toujours une case libre pour lui.

**Pourquoi `execvp` ?** Le `p` veut dire qu'il cherche la commande dans le `PATH` : on peut taper `ls` au lieu de `/bin/ls`.

Code : [`enseash_q6.c`](https://github.com/DjakSako/enseash-tp/blob/main/enseash_q6.c)
