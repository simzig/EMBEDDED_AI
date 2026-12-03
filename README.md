# Embedded AI : MLP MNIST sur STM32 (X-CUBE-AI, AIfES) et sur Zynq avec une IP d'accélération

Projet de la majeure Embedded AI (Mines Saint-Étienne, O. Potin).

Objectifs :
1. Inférence d'un réseau de neurones sur STM32 avec X-CUBE-AI.
2. Inférence du même réseau sur STM32 avec la bibliothèque AIfES, et analyse de son code.
3. AIfES sur l'ARM d'un Zynq, puis proposition d'une IP matérielle qui accélère son calcul.

Matériel :
- STM32L4R9I-Discovery (Cortex-M4, 120 MHz, 2 Mo de Flash, 640 Ko de RAM)
- ZedBoard (Zynq xc7z020, Cortex-A9 à 666 MHz, logique programmable à 100 MHz)
- STM32CubeIDE 1.18 + X-CUBE-AI 10.2, Vivado/Vitis 2024.2, AIfES-Converter 1.0.0

## Le modèle

MLP entièrement connecté : 784 → 512 → 256 → 128 → 64 → 10 (ReLU, softmax en sortie), 575 050 paramètres, soit 2,3 Mo en float32.
Une inférence coûte 574 080 multiplications-additions (MAC), dont 70 % dans la première couche (784 × 512).

Le réseau est défini et entraîné sur MNIST dans `emnist.ipynb` (entrées normalisées entre -0,5 et 0,5). Deux entraînements de ce même réseau sont utilisés dans le dépôt :

| | Fichier | Origine | Utilisé pour |
|---|---|---|---|
| Modèle A | `models/5dense-mnist-10class-finetuned/` (SavedModel) | `emnist.ipynb` actuel | AIfES f32 sur le Zynq (`convert.py` → `f32/mnist_mlp/`) |
| Modèle B | `models/5dense-mnist-10class-finetuned.h5` | version de septembre du notebook (commit `0f4f9b0`, qui exporte aussi le `.tflite`) | X-CUBE-AI (`stm32_xcubeai/5dense-mnist-10class-finetuned.tflite`) et AIfES Q7 sur STM32 (`convert_q7.py` → `q7/mnist_mlp/`) |

La version de septembre du notebook a été remplacée par l'actuelle lors de la fusion des historiques (commit `2bdf048`) ; elle reste consultable dans l'historique. Les deux modèles ont la même architecture, donc le même nombre d'opérations, mais des poids différents. Sur le Zynq on ne mesure pas de précision : on compare le calcul du CPU et celui de l'IP sur la même entrée. Toutes les précisions données plus bas concernent donc le modèle B.

Les scripts de conversion régénèrent exactement les headers présents dans le dépôt.

L'évaluation sur carte utilise le script du cours `Communication_STM32_NN.py` : il envoie les 100 premières images de test par UART (784 float32), la carte renvoie les 10 probabilités sur un octet chacune, et le script calcule la précision. Les fichiers de test `MNIST_xtest_NN_C2_16_10.npy` et `MNIST_ytest_NN_C2_16_10.npy` sont ceux fournis sur le campus. Ils ne sont pas dans le dépôt (63 Mo) et doivent être placés à la racine.

Sur ces 100 images, le modèle B fait 91 % sous Keras, alors que son entraînement (notebook de septembre) annonce 97,6 % en validation. L'écart vient de la normalisation : le réseau a été entraîné avec des pixels entre -0,5 et 0,5, mais les `.npy` du cours sont entre 0 et 1 et le script les envoie tels quels. `eval_normalisation.py` le vérifie sous Keras : 91 % avec les entrées brutes, 100 % sur les mêmes 100 images en retirant 0,5. Toutes les évaluations sur carte ci-dessous utilisent les entrées brutes, comme le script du cours : elles sont comparables entre elles et avec les 91 % de Keras. Pour retrouver la précision du modèle, il suffirait de soustraire 0,5 aux entrées (dans le script ou dans le firmware).

## Arborescence

```
.
├── README.md
├── emnist.ipynb                  entraînement du MLP
├── models/                       modèle A (SavedModel) et modèle B (.h5)
├── convert.py                    modèle A → header AIfES f32
├── convert_q7.py                 modèle B → header AIfES Q7
├── eval_normalisation.py         précision Keras du modèle B selon la normalisation des entrées
├── f32/mnist_mlp/                header AIfES f32 généré
├── q7/mnist_mlp/                 header AIfES Q7 généré
├── Communication_STM32_NN.py     script d'évaluation par UART (cours)
├── output.txt                    sortie de l'évaluation X-CUBE-AI
├── stm32_xcubeai/                projet CubeIDE X-CUBE-AI (EAI)
│   ├── EAI.ioc
│   ├── X-CUBE-AI/App/app_x-cube-ai.c        protocole UART + mesure du temps
│   ├── X-CUBE-AI/App/mnist_generate_report.txt
│   ├── 5dense-mnist-10class-finetuned.tflite
│   └── temps_inference.png
├── stm32_aifes/                  projet CubeIDE AIfES Q7 (AIFES2)
│   ├── AIFES2.ioc
│   ├── Core/Src/main.c           protocole UART + inférence + mesure du temps
│   ├── Core/Inc/aifes_q7_*.h     modèle Q7
│   ├── Core/aifes/               bibliothèque AIfES
│   ├── output_aifes_q7.txt
│   └── temps_inference.png
└── fpga_zynq/
    ├── mult_float.sv, mult_float_tb.sv     multiplieur flottant + testbench
    ├── mac_float.sv, mac_float_tb.sv       MAC flottant + testbench
    ├── ip_repo/                            IP AXI4-Lite (fmul_ip) qui contient le MAC
    ├── hw/                                 block designs (.tcl) et plateformes (.xsa)
    ├── vitis/aifes_app/                    AIfES seul sur le Cortex-A9
    ├── vitis/mac_app/                      AIfES avec l'IP MAC (+ test_ip_mac.c : test unitaire de l'IP)
    └── captures/
```

Les Drivers STM32, le BSP Vitis et les dossiers de build ne sont pas versionnés. Ils se régénèrent à partir du `.ioc` et du `.xsa` (voir « Reproduire »). L'IP `fmul_ip` utilise les sources `mult_float.sv` et `mac_float.sv` placées à la racine de `fpga_zynq/` : elle s'utilise depuis ce dépôt, pas copiée seule.

## Analyse du code AIfES

En suivant les appels depuis `aifes_f32_fnn_inference()` (header généré par AIfES-Converter) :

1. `aialgo_inference_model()` puis `aialgo_forward_model()`, qui appelle `forward` sur chaque couche (`basic/base/aialgo/aialgo_sequential_inference.c`)
2. `ailayer_dense_forward()`, qui appelle `layer->linear()` (`basic/base/ailayer/ailayer_dense.c`)
3. `aimath_f32_default_linear()` : produit vecteur × matrice + biais en trois boucles imbriquées (`basic/default/aimath/aimath_f32_default.c`)

Les ReLU et le softmax représentent environ 1 000 opérations, contre 574 080 MAC : presque tout le temps est dans `aimath_f32_default_linear()`. C'est donc cette fonction qu'il faut accélérer.

`layer->linear` est un pointeur de fonction, affecté dans `basic/default/ailayer/ailayer_dense_default.c`. On peut le faire pointer vers notre propre fonction sans modifier la bibliothèque. AIfES utilise déjà ce mécanisme pour sa version optimisée ARM (dossier `basic/cmsis`), et c'est par là qu'on branche l'IP sur le Zynq.

Dans la boucle interne, les poids sont lus avec `b_data[k*n_out + j]`, c'est-à-dire avec un pas de `n_out` floats : 2 Ko entre deux lectures pour la première couche. En Q7, AIfES-Converter génère des couches `dense_wt` avec la matrice transposée, ce qui rend la lecture contiguë.

## Partie STM32

### X-CUBE-AI

Projet `stm32_xcubeai/` : le modèle B (`.tflite`) est importé dans X-CUBE-AI avec la compression « low ». D'après `mnist_generate_report.txt`, les matrices de poids des trois premières couches (99 % des poids) sont stockées en `lut8_float` : chaque poids est un index sur 8 bits dans une table de valeurs flottantes, et le calcul reste en float. Les deux dernières couches restent en float. Les poids passent de 2,3 Mo à 593 Ko.

`app_x-cube-ai.c` contient le protocole UART du script d'évaluation et la mesure du temps de `ai_run()` avec le compteur de cycles du Cortex-M4 (DWT), lue dans les Live Expressions du débogueur.

Résultat : 91 % sur les 100 images (`output.txt`), comme Keras.

![Temps X-CUBE-AI](stm32_xcubeai/temps_inference.png)

### AIfES Q7

En f32, les poids AIfES font 2 300 200 octets, plus que les 2 Mo de Flash. On utilise donc la quantification Q7 d'AIfES : poids sur 8 bits, biais sur 32 bits, calcul en entiers. `convert_q7.py` utilise les 1 000 premières images de test pour fixer les paramètres de quantification (décalage et zéro de chaque couche) ; elles incluent les 100 images de l'évaluation.

AIfES-Converter (2022) n'est pas compatible avec Keras 3. Le script reconstruit donc le réseau sous `tf_keras` et y recopie les poids du `.h5`, puis affiche sa précision sur les 100 images (91 %).

Le projet `stm32_aifes/` a été créé à partir de la carte dans CubeIDE, avec le même USART2 que le projet X-CUBE-AI. Le lecteur de carte SD, activé par défaut, a été désactivé (son initialisation échoue sans carte). La bibliothèque est dans `Core/aifes/` (chemin d'include `../Core/aifes`), et le projet est compilé en `-O2`. `main.c` reprend le même protocole UART, puis :

```c
uint32_t t0 = DWT->CYCCNT;
aifes_q7_fnn_inference(input_data, output_data);
cycles_inference = DWT->CYCCNT - t0;
```

Le temps mesuré comprend aussi la conversion des entrées float en Q7 et celle des sorties en float.

![Temps AIfES Q7](stm32_aifes/temps_inference.png)

### Comparaison

| Modèle B, STM32L4R9 à 120 MHz | X-CUBE-AI (compression low) | AIfES Q7 |
|---|---|---|
| Précision sur 100 images | 91 % | 93 % (91 % sans les égalités, voir ci-dessous) |
| Poids en Flash | 607 528 o | 578 044 o |
| RAM pour l'inférence | 5 184 o (buffer d'entrée compris) | 1 588 o (+ 3 136 o pour l'entrée float, déclarée dans `main.c`) |
| Temps d'une inférence | 49,7 ms | 79,2 ms |
| Cycles par MAC (574 080 MAC) | 10,4 | 16,5 |

Les deux fichiers de sortie (`output.txt` et `stm32_aifes/output_aifes_q7.txt`) se trompent tous les deux sur les images 5, 9, 16, 34, 49, 50 et 86 (sur la 86, pas avec la même classe : 8 pour X-CUBE-AI, 9 pour AIfES). La différence de score vient des images 39 et 66 : en Q7, deux classes y sortent avec exactement la même probabilité, et `np.argmax` prend la première, qui se trouve être la bonne. X-CUBE-AI se trompe sur ces deux images. L'image 16 est aussi une égalité, mais tombée du mauvais côté. Les 93 % ne montrent donc pas que le Q7 est meilleur : la quantification change quelques sorties (égalités, image 86) sans changer le nombre d'erreurs réelles.

Les deux outils occupent environ la même Flash. X-CUBE-AI est 1,6 fois plus rapide, mais les deux ne calculent pas de la même façon (float avec poids indexés pour X-CUBE-AI, entiers 8 bits pour AIfES). Une explication probable est que la bibliothèque de X-CUBE-AI est fournie précompilée et optimisée pour le Cortex-M4, alors qu'AIfES « default » est du C générique qui doit compiler sur n'importe quelle cible. En contrepartie, AIfES est open source et portable : c'est ce qui permet d'exécuter la même bibliothèque sur le Zynq, de lire son code et d'y brancher une IP. Rien de tout ça n'est possible avec X-CUBE-AI, qui ne fonctionne que sur STM32. AIfES propose aussi une version de ses calculs basée sur CMSIS-NN (`basic/cmsis`), qui n'a pas été testée ici.

## Partie Zynq

### AIfES sur le Cortex-A9

Application `fpga_zynq/vitis/aifes_app` : bare-metal, modèle A en f32 (les 2,3 Mo de poids sont en DDR), compilée en `-O2`, temps mesuré avec `XTime_GetTime()` sur une moyenne de 100 inférences.

Temps : 31,3 ms par inférence, soit 54,5 ns ou 36 cycles par MAC. C'est beaucoup pour une seule multiplication-addition. Le même calcul sur 784 valeurs contiguës ne prend que 7,7 ns par MAC (`test_ip_mac.c`, capture plus bas). L'écart vient très probablement des accès mémoire : les poids ne tiennent pas dans le cache et sont lus avec un pas de 2 Ko.

### Conception de l'IP

Première étape : `mult_float.sv`, un multiplieur flottant autour de l'IP Xilinx Floating-point (latence 8, un résultat par cycle). Latence mesurée en simulation : 9 cycles.

Mais remplacer seulement l'opérateur `*` demanderait d'envoyer x et w à l'IP puis de relire le produit, pour chaque MAC. On a donc fait un MAC : `mac_float.sv` enchaîne le multiplieur et un additionneur flottant (latence 11) et garde l'accumulateur dans l'IP. Le processeur n'envoie que x et w, et ne lit la somme qu'une fois par neurone. Latence mesurée en simulation : 21 cycles (9 + 11 + 1), soit 210 ns à 100 MHz.

Le testbench `mac_float_tb.sv` calcule deux neurones : 1×2 + 3×0,5 + (−1,5)×2 = 0,5, puis 0,1×0,2 + 0,3×0,4 + 0,5×(−0,6) + 0,7×0,8 = 0,4. Les résultats intermédiaires sont égaux bit à bit aux valeurs attendues en float32.

![Simulation mac_float](fpga_zynq/captures/mac_float_tb.png)

Le MAC est intégré dans une IP AXI4-Lite. Elle s'appelle `fmul_ip`, parce qu'elle a été créée pour le multiplieur seul puis étendue au MAC. Elle est placée à l'adresse 0x43C0_0000 :

| Offset | Registre | Rôle |
|---|---|---|
| 0x00 | X | entrée x (écriture) |
| 0x04 | W | entrée w (l'écriture lance le MAC) |
| 0x08 | ACC | accumulateur (lecture) |
| 0x0C | CTRL / STATUS | écriture bit 0 : remise à zéro de l'accumulateur ; lecture bit 0 : MAC terminé |

![Block design](fpga_zynq/captures/block_design.png)

### Résultats sur la carte

Test unitaire (`vitis/mac_app/test_ip_mac.c`, qui était le `main.c` de `mac_app` au commit `c073c68`) : l'IP redonne les deux neurones du testbench, et un neurone de 784 entrées non nulles donne le même résultat sur le CPU et sur l'IP, au bit près.

![Test unitaire de l'IP](fpga_zynq/captures/uart_test_ip_mac.png)

AIfES complet (`vitis/mac_app/src/main.c`) : la fonction `linear_mac()` remplace `aimath_f32_default_linear()` dans les cinq couches, via `dense_layer_N.linear`. Pour chaque neurone, elle remet l'accumulateur à zéro, envoie les n_in couples (x, w), lit la somme et ajoute le biais. Le programme compare les deux calculs sur une entrée fixe (image nulle).

![AIfES CPU vs IP](fpga_zynq/captures/uart_aifes_cpu_vs_ip.png)

| | CPU seul | Avec l'IP MAC |
|---|---|---|
| Sorties | référence | identiques bit à bit (0 différence) |
| Temps d'une inférence | 31,3 ms | 447,9 ms |
| Temps par MAC | 54,5 ns | 780 ns |

### Pourquoi l'IP est plus lente

Le même programme mesure le coût des accès au bus : 193 ns pour une écriture AXI et 170 ns pour une lecture. Pour chaque MAC, le processeur fait :
- 2 écritures (x et w) : 386 ns ;
- 2 lectures du statut en moyenne (la première arrive avant la fin du calcul) : 340 ns.

Soit 726 ns sur 780 ns : environ 93 % du temps passe dans les échanges sur le bus. Le calcul lui-même (210 ns) se fait pendant l'écriture de w et la première lecture du statut, d'où la deuxième lecture.

Le bus n'est pas la seule limite. Notre MAC traite un couple (x, w) à la fois et attend la fin de l'addition avant d'accepter le suivant : 210 ns par MAC. Même avec un bus gratuit, l'inférence prendrait 574 080 × 210 ns ≈ 120 ms, toujours plus que les 31 ms du CPU. Pour aller plus vite, il faudrait agir sur les deux :
- moins de transactions : charger le vecteur x une seule fois par couche dans une mémoire interne à l'IP (BRAM), envoyer les poids en continu (AXI-Stream avec DMA) et ne lire le résultat qu'à la fin d'un neurone ;
- un MAC qui accepte un couple par cycle : les IP flottantes sont déjà pipelinées (un résultat par cycle), c'est l'accumulation qu'il faudrait réorganiser (par exemple plusieurs sommes partielles additionnées à la fin).

## Reproduire

STM32 (X-CUBE-AI ou AIfES) :
1. Ouvrir le projet dans STM32CubeIDE 1.18, ouvrir le `.ioc` et générer le code (régénère `Drivers/`).
2. Build, puis Debug sur la carte, puis Resume. Ajouter `temps_inference_ms` dans les Live Expressions.
3. Placer les `.npy` à la racine, régler `PORT` dans `Communication_STM32_NN.py`, puis lancer `python Communication_STM32_NN.py`.

Zynq :
1. Dans Vitis 2024.2, créer une plateforme à partir de `fpga_zynq/hw/aifes_mac_wrapper.xsa` (ou `aifes_system_wrapper.xsa` pour AIfES seul).
2. Créer une application vide et y copier `vitis/mac_app/src/` (ou `aifes_app/src/`).
3. Build, Run, et ouvrir un terminal série à 115200 bauds.

Conversions (Python 3.12, TensorFlow 2.20) : `pip install tf_keras "setuptools<81"` puis `pip install --ignore-requires-python --no-deps AIfES-Converter`. Ensuite lancer `python convert.py` ou `python convert_q7.py` depuis la racine.

## Conclusion

Le même MLP tourne sur la STM32 avec les deux outils, à la même précision que Keras (91 %, limitée par la normalisation des entrées du script et non par le portage) et avec environ la même Flash. X-CUBE-AI est plus rapide (49,7 ms contre 79,2 ms), et AIfES est obligé de passer en Q7 pour tenir en Flash. Sur le Zynq, la lecture du code AIfES montre que tout le calcul passe par une seule fonction, remplaçable par un pointeur. L'IP MAC qu'on y a branchée donne des résultats identiques au CPU, mais elle est 14 fois plus lente : chaque MAC coûte quatre transactions sur le bus AXI-Lite (93 % du temps), et le MAC lui-même n'accepte qu'un couple toutes les 21 périodes d'horloge. Pour battre le CPU, il faudrait à la fois réduire les transactions (BRAM pour les entrées, flux de poids par DMA) et pipeliner l'accumulation.
