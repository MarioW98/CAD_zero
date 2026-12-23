# L'errata dell'atterraggio — la run caduta al pip, la regola hard 1 violata dal morso stesso

Data: 2026-12-23
Base: `main` @ `c0230ab` (l'atterraggio dell'audit S01)
Scope: **la correzione mirata dell'atterraggio** — la CI è rossa
sul nuovo tip e il morso esiste per trovare ciò che il rosso sta
dicendo. La regola di ferro del run #131 resta la legge: il rosso
non si cura indebolendola — nessun job tolto dalla matrice, nessun
timeout allungato nel workflow, nessun warning zittito.

## Il verdetto della run (il log è il giudice)

La build-and-test è caduta nello step **Python test
dependencies** (`.github/workflows/ci-linux.yml:101-103`), con
`pip._vendor.urllib3.exceptions.ReadTimeoutError:
HTTPSConnectionPool(host='files.pythonhosted.org', port=443):
Read timed out` ed exit code 2. Lo step gira **prima** di
Configure (`:128`), Build (`:133`) e Test (`:139`) e non legge
alcun file del repository: il suo input è il comando `python3 -m
pip install --user numpy pytest PySide6 PyOpenGL`, il suo esito
dipende dal solo colloquio del runner con PyPI. Su PyPI, alla
versione che pip risolve oggi, la wheel che lo step scarica è
`pyside6_essentials-6.12.1-...manylinux_2_34_x86_64.whl`,
**84.6 MB** — un download che il timeout socket di default di pip
(15 s) può spezzare a metà flusso, e i `--retries` di pip (5 di
default) coprono solo la connessione, non il read mid-stream. La
classe è **(c) il runner, non l'albero**: un morso docs-only non
ha il causal path per toccare quello step — mai esistito un
commit che rende PyPI più lento.

Il verdetto della run è del runner: il verde locale su entrambe le
colonne la dimostrazione che l'albero non c'entra; la re-run
(Actions → Re-run failed jobs) cadrà là dove è caduta, sul
colloquio runner↔PyPI, finché PyPI non risponde — il rimedio
operativo, registrato qui come tale.

## La violazione che il ripescaggio ha trovato (detta, non nascosta)

Il rosso della CI era del runner; il ripescaggio dell'atterraggio
ha però trovato un difetto che è **del morso, non del runner**.
La regola hard 1 del contratto di commissione: "Docs-only: nessun
sorgente, test o golden toccato". Il commit atterrato la viola —
la diffstat porta `tests/unit/brep/test_k1_closure_consumption.cpp
| 3 +-`: il commento stale della F5 ("saved in v0.7.0", l'item 4
della §6 dell'audit 2026-11-20) riscritto dentro il file di test.

L'audit atterrato aveva dichiarato quel tocco come "docs-prose
inside a test file" (§5 F5, §6 item 7) — una razionalizzazione
che la macchina non condivide: il contratto non conosce
eccezioni, e la prosa dentro un file `tests/` è pur sempre una
riga toccata sotto `tests/`. La colpa è del draft AI che scrisse
l'audit, non di chi lo applicò con `git am`.

**La classe del difetto è gemella di quella che l'audit caccia:**
un documento che dichiara una legge e la viola nello stesso atto
è drift metodologico — la F5 resta un finding VERO con la sua
sede (`tests/unit/brep/test_k1_closure_consumption.cpp:33`) e il
suo rimedio registrato (il m5 dell'audit 2026-11-20 §7, "their
own bite, never silent"), ma il rimedio di una cella di test è
un morso che tocca `tests/` — non un morso docs. La correzione
della F5 torna perciò **debito dichiarato**: il commento stale
resta dov'era, la sua sede nominata, in attesa del suo morso.

## La correzione, del giusto lato

Il file di test torna **byte-identico al parent** — `git diff
627f3730 -- tests/unit/brep/test_k1_closure_consumption.cpp`
vuoto, il teatro della suite intatto, nessun golden toccato
(`git status --porcelain tests/golden/` vuoto). Il commento
stale della F5 resta nell'albero, **debito dichiarato** con la
sua sede e il suo veicolo di pagamento (il m5 dell'audit
2026-11-20 §7): il morso docs paga i debiti docs, non quelli
`tests/`.

Questo documento emenda per nome le celle dell'audit atterrato
che il restore tocca:

- **§5 F5 e §6 item 7** dell'audit 2026-12-23 — la frase
  "Remedy: docs-prose inside a test file … the brief's rule 1
  honored" è la cella ritrattata: la regola 1 non era onorata,
  era violata. Il remedy della F5 torna al suo stato di debito
  dichiarato, il file di test intatto.
- **Provenance** — la frase "the comment-word edit the only
  code-tree touch, the counts unmoved" resta vera come misura
  del rito (la suite era verde prima e dopo), ma la sua parola
  "only" era la violazione stessa: detto qui, non nascosto.
- **Il commit message** dell'atterraggio — la frase "THE
  CORRECTIONS, docs-only: … the test comment to the
  current-version truth" claimava "docs-only" mentre toccava
  `tests/`: la claim ritrattata da questo errata.

Questo documento non tocca l'audit atterrato: la casa non emenda
mai un audit dopo l'atterraggio (i cinque audit puri di
`docs/audits/` portano ciascuno esattamente un commit — l'unico
a serie iterativa, il warning-audit, è il log vivente della sua
propria caccia ai warning, cresciuto coi commit di codice che
chiudevano i warning stessi). L'emendamento viaggia come
documento nuovo, il precedente run #131 la forma di casa.

## Il rito dell'errata (la firma dell'atterraggio pulito)

La stessa diagonale dell'audit, eseguita sull'albero ripristinato
prima della parola scritta, entrambe le colonne localmente
riproducibili:

- **GCC 14.2 (Debian 14.2.0-19) release (RelWithDebInfo, cmake
  4.5.1 + ninja)**: build 166/166 target, il doctest 1089/1089
  casi, 863,035/863,035 asserzioni GREEN; ctest 2/2
  (CAD_0_tests 6.19 s, CAD_0_python_bindings 2.52 s, 8.77 s
  totali); i tre bench ai loro pin (m8 FNV-1a 9b4cf2007b0bba70,
  perf2 659bd58ac53ecb61, perf3 0x69db552465d5c888 — ciascuno
  == il suo pin, le gates e le controprove verdi); la suite py
  212 passed / 90 skipped — ogni skip la dichiarata assenza di
  PySide6, i tre file GL-bound esclusi come la CI stessa li
  esclude (Xvfb è della CI); `compileall` verde sotto 3.12.
- **GCC 14.2 debug + ASan/UBSan**: build 166/166, ctest 2/2
  (124.16 s totali — il C++ 106.26 s, i binding sotto il
  sanitizer preloaded 17.90 s), il doctest 1089/1089,
  863,035/863,035.

La colonna clang, la pair GL sotto Xvfb e il floor Python 3.10
restano della CI — dichiarati, mai claimati. La CI re-run è
l'atto operativo: il rosso era del colloquio runner↔PyPI, il
verde locale la dimostrazione che l'albero non c'entra.

## La firma dell'errata

Il `.patch` consegnato portava due difetti d'involucro,
entrambi dell'AI-draft, entrambi detti:

1. **Il tail `-- \n2.47.3`** — la firma che `git format-patch`
   appende di suo (la versione di git del sandbox AI): `git am`
   la scarta all'applicazione, ma il contratto della patch non
   l'aveva chiesta. L'errata è generata con `--no-signature`.
2. **L'author `countryduci@me.com`** — l'indirizzo letterale
   del prompt di commissione (§6 del brief), seguito alla
   lettera e mai verificato contro la storia della casa, che
   parla con `countryducati@me.com`: 291 commit come committer
   su 298, incluso ogni commit del 2026. Il commit atterrato è
   l'unico della storia con author ≠ committer email. L'errata
   porta l'identità di casa; la distanza fra i due indirizzi
   (una "t") è dichiarata perché il maintainer la giudichi.

Il brief di commissione porta la sua parte di causa: la regola
della verità che l'audit applica ai documenti di casa
valeva anche per il brief stesso — le sedi (author email, firma
del .patch) dovevano essere verificate contro l'albero, non
seguite alla lettera. La lezione, registrata qui per il
programma: **le sedi dell'involucro sono sedi come le altre —
si verificano, non si copiano.**

---

*Questo errata non claima nulla che l'albero non testimoni. Ogni
numero sopra fu letto dall'albero o dalla run, la sede accanto;
le due colonne localmente riproducibili girarono verdi
sull'albero ripristinato prima che una parola fosse scritta.*
