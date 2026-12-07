# Ressources de shaders par reflexion

## Objectif et decisions

Ajouter un parametre ou une texture a un shader ne doit plus demander de modifier le renderer, ses structs ou ses layouts de materiaux. Le shader definit son contrat ; les materiaux fournissent les valeurs et ressources.

Decisions confirmees : reflexion automatique du SPIR-V, API de parametres par nom, migration de tous les shaders existants et de l'inspecteur. Aucun changement de code pendant cette phase de planification.

## Constat local

- `mvel/vkapi/Renderer.hpp:26-36` melange camera/lumiere et parametres nuages dans `UniformBufferObject` ; les reglages nuages appartiennent aussi directement au renderer (:72-78).
- `mvel/vkapi/Pipeline.cpp:194-215` impose les memes deux layouts a chaque pipeline : UBO + SSBO global, puis quatre textures PBR.
- `mvel/vkapi/Renderer.cpp:199-242` alloue et ecrit toujours quatre textures ; le pool ne prevoit aucun UBO de materiau (:128-143).
- `mvel/Material.hpp`, les loaders, `Skybox.cpp` et `MaterialUI.cpp` encodent ces quatre textures en dur.
- `src/Clouds.cpp:115-118` transmet les bornes du volume au renderer global ; `HierarchyUI.cpp:104-112` modifie ses reglages globaux.
- Les pipelines chargent un seul SPIR-V avec deux entry points, `vertMain` et `fragMain`. Aucun outil de reflexion n'est integre. La compilation Slang est manuelle dans `compile.bat` / `compile.sh` ; la section CMake correspondante est commentee.
- Les matrices objets sont deja dans un SSBO, adresse par un push constant `objectIndex`. Conserver cette approche.
- Modifications utilisateur presentes avant le chantier : `mvel/shaders/clouds.slang` et `clouds.spv`. Preserver le travail courant, notamment le bruit procedural ; ne pas restaurer une version Git precedente.

## Architecture cible

### Deux sets, pas quatre nouveaux niveaux

| Portee | Contrat | Proprietaire |
| --- | --- | --- |
| Set 0, binding 0 | Bloc commun camera, matrices, lumiere | Renderer, une copie par frame en vol |
| Set 0, binding 1 | SSBO des matrices objets | Renderer, une copie par frame en vol |
| Set 1 | Zero ou plusieurs UBO et textures declares par ce shader | Instance de materiau, copies GPU par frame en vol |
| Push constants | `uint objectIndex`, vertex | Renderer, contrat stable existant |

Le petit bloc commun reste volontairement partage. Retirer tous les champs specifiques aux nuages. Ne pas ajouter de temps, de ressources de passe ou d'autres donnees sans consommateur actuel.

Le layout du set 0 et la plage de push constants restent canoniques et compatibles entre pipelines, meme si un shader n'en utilise qu'une partie. La reflexion valide leur ABI ; elle genere le layout du set 1. Un shader sans set 1 n'entraine ni allocation ni binding de materiau GPU.

### Contrat et donnees separes

- Ajouter une representation `ShaderInterface` issue de la reflexion : bindings, types, stages, tailles de blocs, membres nommes, offsets, dimensions et strides de matrices. Conserver ces metadonnees independamment de la duree de vie du module de reflexion.
- Le CPU `Material` contient un nom, des valeurs typees et des associations nom de texture -> textureID, avec revision. Remplacer les quatre membres PBR fixes ; aucune ressource Vulkan dans cette structure.
- Conserver `pipelineID` dans `RenderComponent` et `RenderItem`. Un meme materiau importe peut fournir les ressources de plusieurs pipelines, qui n'en consomment qu'un sous-ensemble. Ne pas refaire le systeme de selection des pipelines.
- L'API d'edition est liee a une interface de shader pour verifier les noms et types avant modification. Elle expose `material.set("densityParams", glm::vec4(...))` et `material.setTexture("noiseMap", textureID)`. Une vue/poignee d'edition sur le materiau CPU suffit ; eviter de coupler son stockage a un unique pipeline.
- Les noms canoniques des membres sont qualifies par bloc et chemin ; autoriser le nom court seulement s'il est non ambigu. Les valeurs inutilisees par le pipeline courant sont conservees, mais jamais uploadees dans ses blocs.
- Ajouter une surcharge optionnelle de materiau par entite, appliquee aux meshes de l'entite lorsqu'elle est presente. Sans surcharge, conserver les `MeshItem::matID` importes. Les nuages utilisent un materiau dedie et une surcharge, pas le materiau partage du modele cube.

## Implementation ordonnee

1. **Integrer la reflexion et fiabiliser la compilation.** Integrer SPIRV-Reflect a revision epinglee, sources minimales et licence sous `libs/spirv-reflect`, selon la convention de dependances vendorees du depot. Ajouter un wrapper moteur et son lien CMake, sans exposer la bibliotheque dans les materiaux. Reflecter chaque entry point utilise et fusionner par `(set, binding)`, avec union des stages et rejet des declarations incompatibles. Extraire les noms et layouts de membres. Verifier que Slang conserve les noms necessaires ; configurer explicitement leur preservation si besoin, et refuser un binaire inexploitable avec diagnostic, sans parser le source Slang en secours.

2. **Generer les layouts de pipeline.** Faire la reflexion avant la creation du pipeline dans `Pipeline.cpp/.hpp`. Garder un set 0 canonique partage, valider les membres presents et leurs offsets contre l'ABI CPU, puis generer le set 1 selon l'interface. Conserver les bindings clairsemes, trier les declarations pour une signature deterministe et ne pas utiliser l'ordre d'enumeration comme numero de binding. Conserver une plage push constant stable de quatre octets vertex ; rejeter une declaration incompatible. Stocker interface/signature et generation avec le pipeline. Une creation echouee ne doit pas remplacer un pipeline valide.

3. **Creer les donnees de materiaux generiques.** Adapter `Material.hpp` et `ResourceManager`. Fournir creation, clonage, edition validee et revisions distinctes valeurs/textures, sans mutation directe des maps par l'editeur. Support initial : scalaires float/int/uint 32 bits, vecteurs correspondants de 2 a 4 composantes, mat4, structs imbriques et textures `Sampler2D` combinees, descriptors de compte 1. Rejeter explicitement les types, arrays, sets et ressources non pris en charge ; ne pas deviner leur packing. Les champs absents d'un UBO sont initialises a zero ; les valeurs non nulles voulues sont posees explicitement par la scene. Les textures PBR importees manquantes conservent le fallback existant texture 0. Une texture requise non renseignee hors de ce chemin d'import donne un diagnostic et empeche le draw concerne, pas un descriptor nul.

4. **Rendre l'allocation et l'upload generiques.** Remplacer `MaterialKey` et `getMaterialSet` par un cache `(pipelineID, generation, materialID)` avec buffers, sets et revisions par frame en vol. Construire les tailles/ecritures depuis l'interface, pas quatre slots fixes. Allouer les UBO a la taille reflechie, mettre le padding a zero et copier les composantes aux offsets reflechis, en respectant stride et majorite des matrices ; aucun `memcpy` aveugle d'une struct GLM. Mettre a jour les valeurs et descriptors du slot courant uniquement apres son fence. Ne pas allouer a chaque frame ni creer une entree par revision. Dimensionner les pools selon les besoins reels ; prevoir des pools supplementaires en cas d'epuisement et leur liberation groupee. Les chemins skybox et outline passent par le meme binding generique ; ne binder que les sets utilises.

5. **Migrer les shaders et consommateurs.** Extraire une declaration Slang commune de frame/objets, utilisee par tous les shaders concernes, sans changer les calculs ou conventions de matrices existants. Normaliser les noms des textures communes (`diffuseMap`, `metallicMap`, `roughnessMap`, `normalMap`) ; supprimer les declarations inutiles, y compris les quatre slots factices du shader simple. La skybox ne declare que sa texture de face. Deplacer les bornes et reglages nuages dans un bloc `CloudParams` en set 1 ; garder le bruit procedural actuel, sans imposer une nouvelle texture. Migrer `AssimpLoader`, `ShapeLoader`, `Skybox`, `src/Clouds.cpp/.hpp` et leurs initialisations vers les noms generiques. Les bornes calculees restent dans la scene et sont ecrites sur son materiau. Supprimer l'etat nuages et son traitement du renderer.

6. **Migrer l'inspecteur.** Dans `MaterialUI.cpp`, `EditorUI.hpp` et `HierarchyUI.cpp`, resoudre le materiau effectif, surcharge comprise, puis enumerer les ressources du pipeline selectionne. Afficher les champs numeriques avec controles generiques, les matrices avec edition simple, les textures avec les previews et le navigateur existants. Supprimer le panneau nuages global. Garder les modifications partagees lorsqu'un materiau est partage, et rendre ce partage visible ; la surcharge des nuages evite une mutation accidentelle du cube partage. Un changement de pipeline conserve les valeurs compatibles et signale les ressources manquantes. La reflexion ne connait ni sRGB ni les valeurs par defaut : garder les conventions de formats du loader PBR et proposer un choix sRGB/lineaire pour les textures generiques, sans inferer cela du type SPIR-V.

7. **Securiser la recreation et le build.** Preserver les pipeline IDs dans `recreateAllPipelines()` (la remise a zero actuelle peut changer leur signification). Apres attente GPU lors d'un remplacement/MSAA, invalider proprement les caches dependants, puis reconstruire paresseusement. En changement de scene et arret, liberer descriptors et buffers avant pools/allocateur ; conserver les valeurs CPU tant que leurs materiaux existent. Compiler les shaders actifs via une cible CMake dependante des sources et includes, noms preserves et variante outline distincte. Garder les chemins runtime utilisables ; adapter les scripts manuels pour ne pas produire des binaires divergents. Regenerer les SPIR-V suivis concernes depuis les sources courantes, sans ecraser le travail utilisateur par une ancienne version.

## Limites et echecs

- V1 : deux sets seulement, UBO de materiaux et textures 2D combinees. Pas de bindless, hot-reload, shader graph, serialisation, generation de structs C++, compute, storage images, chargement de textures 3D ou refonte du rendu multipasse.
- Un SPIR-V invalide, une collision de bindings, un ABI global incompatible ou un type non supporte echoue a la creation avec shader/entry point/set/binding identifies.
- Un nom inconnu ou ambigu et une valeur de mauvais type echouent a l'edition avec le chemin attendu. Un materiau incompatible avec un nouveau pipeline est signale avant soumission ; l'editeur reste utilisable et le draw invalide est ignore avec diagnostic deduplique.
- L'outline peut n'utiliser aucune texture apres optimisation ; ne pas lui imposer le layout materiau du shader anime. La skybox conserve le layout global canonique meme sans SSBO actif.
- Le temps GPU impose des copies par frame : aucune ecriture de descriptor/buffer encore utilise par une autre frame. Tout changement destructif exceptionnel attend le GPU ; pas de `waitIdle()` pour une simple edition de valeur ou de texture.

## Validation et acceptation

1. Ajouter des tests CPU/CTest de reflexion et packing sur des fixtures Slang compilees : deux entry points, stages fusionnes, set 1 absent, binding non contigu, plusieurs UBO, noms qualifies/ambigus, vec3 suivi d'un scalaire, struct imbriquee et mat4 non symetrique. Verifier aussi les erreurs de type, ABI global incompatible, ressource manquante et type non supporte. Aucun contexte Vulkan requis pour ces tests.
2. Reconfigurer le build avec son generateur existant, puis `cmake --build build --config Debug --target factory` et `ctest --test-dir build -C Debug --output-on-failure`. Le cache local annonce Visual Studio 18 2026 ; ne pas lui imposer Ninja. Lancer les validations SPIR-V du SDK sur les sorties si disponibles.
3. Avec les validation layers Vulkan, verifier default, wireframe, PBR, PBR normal, anime + outline, skybox et nuages. Tester changement de pipeline, remplacement repete de textures, croissance du SSBO, MSAA et allers-retours entre scenes, sans erreur de layout/lifetime et sans croissance du cache a chaque edition.
4. Verifier deux volumes nuages sur le meme modele, avec materiaux distincts, bornes et densites independantes. Modifier un seul materiau ne change ni l'autre volume ni un objet PBR.
5. Ajouter temporairement un champ float et une texture 2D a un shader de test : recompilation, edition par nom et apparition dans l'inspecteur, sans modification de `Renderer` ou des layouts C++. Retirer le changement temporaire, conserver la fixture de test.
6. Inspecter le diff final : aucun champ nuages dans l'UBO global/renderer, aucun layout materiau a quatre textures impose par le moteur, travail utilisateur preserve. Documenter les tests non executables dans l'environnement sans les presenter comme reussis.

Le chantier se livre comme une migration coherente : pas de second chemin legacy a maintenir. Aucune question de produit bloquante restante.
