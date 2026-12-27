# Mega Man Battle Network 4: Violet Eclipse

> **Traducción al español (borrador, 2026-11-27).** La referencia es el borrador en inglés, `docs/player-readme-draft.md`: si algo no coincide, manda el inglés. Los nombres oficiales en inglés de chips, Navis, Souls y lugares se mantienen sin traducir. El texto final, los créditos y la licencia siguen abiertos: véase `docs/release-checklist.md`.

Violet Eclipse es un parche de fans para **Mega Man Battle Network 4**. Te permite completar el juego, con todos los Double Souls, todos los chips y todos los jefes, en **una sola partida guardada**: sin segundo cartucho, sin cable link, sin tarjetas e-Reader. Hay un parche para **Red Sun** y otro para **Blue Moon**. Cada uno es un juego completo.

## Qué necesitas

- Una ROM estadounidense (USA) del juego, volcada legalmente. El parche la comprueba:

  | Parche | ROM | SHA-1 |
  |---|---|---|
  | `bn4_rs_overhaul.bps` | Mega Man Battle Network 4: Red Sun (USA) | `a97e96a7da03abd70f7953328e511b9fa29179f1` |
  | `bn4_bm_overhaul.bps` | Mega Man Battle Network 4: Blue Moon (USA) | `5e017c803ddc768efb8010314b46bc17e9757f71` |

- Un aplicador de parches BPS, como Flips: abre el `.bps`, elige tu ROM y guarda la copia parcheada. Conserva tu ROM original.

## Qué cambia

**Los 13 Double Souls en una sola partida**
- Los 12 Souls se pueden conseguir en cualquiera de las dos versiones. Nueve **combates amistosos** en los torneos (3 por torneo, en las rondas previas a la final) te dan el Soul del Navi al que te enfrentas: Guts, Fire, Number, Wind, Metal, Wood, Search, Thunder y Junk. Un Navi deja de aparecer cuando ya tienes su Soul. Si pierdes, puedes reintentarlo. Los otros tres (Aqua, Roll, Proto) son los Navis fijos de cada torneo, los mismos en las dos versiones.
- Un nuevo 13.º Soul, el **Duo Soul**, se obtiene al vencer a Duo (en el combate de la historia o en cualquier revancha), junto con el chip Duo (D, una sola vez). Tiene sus propios colores, un disparo cargado de puño de 180 de daño, AirShoes + FloatShoes y un escudo Reflect.
- La pantalla de estado muestra todos los Souls (R / L cambian de página), y la estrella de Souls completados exige los 12.

**Todos los chips**
- Los botines que difieren entre versiones ahora salen de la tabla de cualquiera de las dos versiones, al 50 %.
- Bass da los chips de Bass de ambas versiones (la pantalla de resultados nombra solo uno; el otro se añade en silencio).
- El Free Tournament presenta a los 12 Navis de Soul sin intercambios por link, de modo que se pueden ganar los 36 chips secretos. Sus premios nunca salen con código `*`: las copias `*` solo se consiguen en el Wildcard Order.
- **Una copia `*` de cada chip.** Todos los chips, desde Cannon hasta los Giga, existen ahora también con código `*`, que combina con cualquier código en la Custom Screen. Se compran en el nuevo **Wildcard Order** de Higsby:
  - Pídele a Higsby un pedido de chips (chip order). Ahora pregunta «A normal order, or a `*` Wildcard order?»; elige **Wildcard order**.
  - Solo aparecen los chips que ya tienes con algún código (los que están en tu Chip Library). Los chips que solo has visto no aparecen.
  - Precios: los chips estándar, 10 veces su precio de pedido normal, como mínimo 50.000 Zenny (hasta 300.000); los secretos, 100.000–200.000; los Mega, 100.000–300.000; los Giga, 500.000.
  - Cada chip se puede comprar **3 veces** (estándar y secretos), **2 veces** (Mega) o **1 vez** (Giga) por partida. Un chip agotado muestra `------`. La cuenta se guarda en tu partida.
  - Las reglas de la carpeta no cambian: siguen los límites de copias por chip, de Mega y de Giga.
- **Program Advances con `*`:** un PA en fila, como GigaCan1 (Cannon A, B, C), se forma ahora con cualquier cantidad de chips `*`, por ejemplo Cannon `*` `*` `*`. Los demás códigos tienen que seguir en fila (Cannon `*` A B sigue sin funcionar, como antes).
- **Duo** y **Grand Prix Power**, antes chips exclusivos de eventos, ya están en el juego con nombre y descripción. El parche público les da imágenes provisionales originales; véase «Problemas conocidos».
- **Z-Saver** y **Grand Prix Power** esperan cada uno en un Blue Mystery Data en un rincón apartado.

**Todos los jefes, tantas veces como quieras**
- **Revanchas en la tienda de Higsby:** los operadores de los 12 Navis de Soul esperan dentro y fuera de la tienda de Higsby. Cada uno aparece cuando posees el Soul de ese Navi. JunkMan no tiene operador: conéctate (jack in) al cubo de basura de la calle de ACDC.
  - Cada Navi sube V1 → V2 → V3 → SP → **SP+** a medida que lo vences con rango S.
- **Revanchas de Duo:** tras el final, elige Continue en la pantalla de título y ve a Meteor Comp 1, donde ahora está la señal de Duo. Sube Duo → α → β → Ω → SP+ con rangos S.
- **SP+**, la nueva dificultad máxima, tras un rango S contra el SP (o Duo Ω): 4.095 HP, el daño que recibes ×1,5, velocidad ×1,25. También cubre a los jefes SP errantes. Ganar da 22.500 Zenny (80 %; 15.000 con la bonificación de Zenny de combate ×1,5) o 50 BugFrags (20 %).

**Dos programas nuevos para el Navi Customizer**
- **StatMAX** (blanco, un solo bloque): Attack, Speed y Charge al nivel 5 y +400 de HP máximo, todo en uno. Es una pieza «plus», así que no la pongas sobre la Command Line o provocará un bug. **Cómo conseguirlo:** vence a Duo. Lo recibes una sola vez, en el combate final de la historia; en una partida que ya pasó el final, te lo da tu primera revancha contra Duo.
- **Custom3** (amarillo, programa sólido de 2×2): +5 chips en la Custom Screen, así que te reparte **10** en lugar de 5. Sigues eligiendo como máximo 5 por turno. Úsalo **en lugar de** Custom1 y Custom2: colocarlo junto con cualquiera de ellos provoca un bug. En SearchSoul y JunkSoul, o cuando aparecen DarkChips, la pantalla muestra como máximo 8. **Cómo conseguirlo:** completa las bibliotecas Standard y Mega y abre el Navi Customizer. Lo recibes una sola vez.

**Mejoras de calidad de vida**
- Un **Frequency Tuner** en la tienda de Higsby fija el nivel de virus (Auto / V1 / V2 / V3). Los Green Mystery Data siguen el mismo ajuste, así que todas las recompensas son alcanzables en cualquier partida.
- Zenny de combate ×1,5.
- HP Memory, los programas de NaviCust de Zenny, Unlocker y LocEnemy cuestan alrededor del 40 % de su precio anterior (redondeado por artículo).
- Se incluye la corrección del escenario de WoodMan (de Prof. 9).
- La Waiting Room rechaza una transferencia por link con una ranura de Navi fuera de rango, en lugar de escribirla en tu partida.

## Dónde encontrar el contenido nuevo

| Qué | Dónde |
|---|---|
| Operadores de revancha (9) y el Frequency Tuner | Dentro de la tienda de Higsby, ACDC Town |
| 2 operadores más (Raika, Raoul) y el cubo de basura (JunkMan) | La calle de ACDC Town, justo fuera de la tienda de Higsby: los dos operadores están en el camino a la derecha del frente de la tienda, y el cubo de basura (un pequeño contenedor morado) está junto a ellos, en la esquina de la plaza de la estatua rosa |
| Combates amistosos (9: tres por torneo) | DenDome Hall (Den Battle), la sala de espera del Castillo (Eagle/Hawk) y el patio de piedra al aire libre con estatuas de esfinge donde espera el torneo Red Sun/Blue Moon (las notas del parche lo llaman el vestíbulo del Colosseum). Están allí desde que empieza un torneo hasta que ganas tu segundo combate en él (para la final ya no están), y cada uno desaparece cuando posees el Soul de ese Navi. Dos tienen una ventana más estrecha: Dex (Den Battle) solo aparece después de ganar tu primer combate, y Raika (Red Sun/Blue Moon) solo antes de él |
| La señal de Duo, un cubo verde con marcas X rosas (revanchas) | Meteor Comp 1, cerca del punto donde llegas por primera vez. Tras los créditos, elige Continue (no New Game+): vuelves a la última partida que guardaste antes del combate final, normalmente dentro del Meteor Comp, y desde entonces la señal está ahí. Vuelve a estar al final de cada partida posterior |
| Wildcard Order (chips `*`) | Higsby, en su tienda de ACDC Town: pídele un pedido de chips y elige «Wildcard order» |
| Z-Saver | Un Blue Mystery Data (un diamante azul pálido) en una pequeña plataforma redonda en el extremo oeste del largo puente amarillo, en la parte occidental de Undernet 1 |
| Grand Prix Power | Un Blue Mystery Data (un diamante azul pálido) en un camino lateral blanco y estrecho, en el sur de ACDC Area 2, justo al lado de un Mystery Data verde sobre una pequeña plataforma redonda |

## Partidas guardadas

Las partidas guardadas existentes de la misma versión funcionan. Los precios de la tienda se actualizan al cargar una, y el Wildcard Order está abierto desde el principio, sin nada comprado todavía. Haz antes una copia de seguridad de tu partida.

No lleves a la ROM original una partida que tenga copias `*` compradas en el Wildcard Order: allí la mayoría de esos chips no tienen código `*`, así que aparecen en blanco en tu carpeta, no se ven en el pack y no se pueden usar en combate. Aun así se conservan en tu partida: al volver a Violet Eclipse siguen ahí. No los muevas en el Folder Edit del juego original.

## Problemas conocidos

- **Versiones públicas:** los chips Duo y Grand Prix Power usan imágenes provisionales originales (un emblema cada uno), no el arte oficial.
- **Biblioteca de chips (Chip Library):** Duo y Grand Prix Power se pueden conseguir y usar en combate, pero no aparecen en la biblioteca (no hacen falta para ninguna estrella de completado).
- **Botín de Bass:** vencer a Bass da los chips de Bass de ambas versiones, aunque la pantalla de resultados solo nombra uno (el otro se añade en silencio).

Lista completa (incluidos los puertos): `docs/known-issues.md`.

## Créditos

- **Prof. 9**: la corrección del escenario de WoodMan («WoodMan Glitch Fix v2.0», de uso libre), y **TextPet** (MIT), la herramienta de texto con la que se construye el parche.
- **Kingcom**: **armips** (MIT), el ensamblador.
- **Alcaro**: **Flips** (GPL-3.0 o posterior), que crea y aplica parches `.bps`.
- **StraDaMa**: las tablas de chips de la comunidad de Mega Man Battle Network, usadas como comprobación en la compilación.
- **Sascha Becker** (*Cyberworld Endless*, MIT), el proyecto **nettai** y la comunidad de desensamblado **dism-exe**: los nombres de símbolos y las notas del motor que hicieron posible encontrar las direcciones.
- Quienes subieron a GameFAQs las partidas guardadas de GameShark de la comunidad, usadas para las pruebas.
- **Jeffrey Pfau** y los colaboradores de mGBA, cuyo emulador usan las compilaciones de prueba.

*Mega Man Battle Network* es una marca registrada de **Capcom**. Violet Eclipse es un parche de fans no oficial, sin relación con Capcom ni respaldado por ella. No contiene datos de Capcom: tú aportas tu propia ROM. Las fuentes del parche, los `.bps` y estos documentos están bajo GPL-3.0-or-later (copyright comaro-sudo and contributors); versión v1.0.0.

Lista completa con licencias: `docs/credits.md`.
