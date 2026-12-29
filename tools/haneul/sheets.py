"""The sheet of every prop: docs/haneul/FICHAS.md. What it is taken from and how it is
made is written here; its size, triangles and materials come from its export.
python tools/haneul/sheets.py"""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LIST = ROOT/'art/haneul/props/list'

# props | the real thing | its parts and how they are made | joints and what holds it | wear, and its cause
SHEETS = """
loot_box | Maleta blindada de un concurso; silueta de la caja de THE FINALS | Cubo con placas biseladas, pozo del emblema, tapa con asa | Cantoneras, cierres de palanca, tacos de goma | Cantos pelados, polvo en las juntas
vault_shut vault_open | Jaula de una bóveda de plató | Zócalo achaflanado, cuatro postes con hombrera, corona y pétalos con bisagra; la caja dentro o el hueco forrado con monedas | Pernos, pistones, rejillas | Pintura saltada en los cantos, suciedad al pie
cash_station station_mark station_mark_on station_mark_a station_mark_b station_mark_c station_mark_d | Cajero de cobro, como un quiosco alto | Armario de chapa, banda con rótulo en relieve, ventana en tres caras, boca con lamas de goma | Puerta con tirador y cerradura, cantoneras, cable a la pared | Cantos pelados, roce junto al pie
statue_light_a statue_light_b statue_light_c statue_light_d statue_medium_a statue_medium_b statue_medium_c statue_medium_d statue_heavy_a statue_heavy_b statue_heavy_c statue_heavy_d | Figura de plástico inyectado del propio traje de cada clase | Traje posado, fundido en una sola malla y reducido; peana torneada con junta de luz | De una pieza | Ninguno: es nueva cada vez
condenser condenser_b condenser_c condenser2 condenser2_b condenser2_c | Unidad exterior de aire partido | Chapa plegada pintada, rejilla de alambre, aspas moldeadas, batería de aletas detrás | Tornillos en los cantos, patas en L, tubos aislados con llave de servicio | Óxido bajo los tornillos, polvo en la tapa, goteo de condensación
chiller | Enfriadora de agua por aire | Bastidor de perfil en U, baterías en V, tres ventiladores, dos compresores, cuadro | Bridas atornilladas y silentblocks sobre bancada | Suciedad en las aletas, cantos pelados del bastidor
blower | Extractor centrífugo de cubierta | Voluta de chapa con bridas, rodete, motor, cubrecorreas | Costura engatillada, pernos, bancada con amortiguadores | Grasa junto al eje, óxido en las bridas
duct duct_leg duct_elbow duct_mouth ceiling_duct | Conducto de chapa galvanizada | Tramos plegados en punta de diamante, codo de cinco gajos, boca con lamas y malla | Bridas atornilladas, engatillado, soportes con patín de goma | Flor del cinc, juntas oscuras, regueros bajo la boca
turbine | Extractor eólico | Álabes curvos remachados a sus aros, cuello y zócalo | Remaches y faldón sellado a la cubierta | Polvo y manchas de agua en el zócalo
tank | Depósito amarillo de cubierta, 3 t | Polietileno acanalado, tapa roscada, nivel y boya | Bancada de perfil con pletinas atornilladas | Decolorado, goteo en la salida
antenna dish | Mástil de televisión y parabólica | Tubo, dipolos, amplificador; disco embutido con nervios y brazo | Abrazaderas en U, tirantes con tensor, placa a la cubierta | Óxido en las abrazaderas
pipes pipes_bend valve | Tubería de agua fría aislada | Coquilla forrada de aluminio, codos por gajos, válvula de compuerta con volante | Bridas de ocho pernos, cunas con patín | Cintas arrugadas, óxido en los pernos
railing handrail coping | Barandilla de cubierta, pasamanos de hospital y albardilla | Tubo soldado; tubo forrado con remates; chapa plegada | Pletinas con anclajes, soportes atornillados, solape sellado | Pintura gastada donde se apoya la mano
screen | Celosía de cubierta | Lamas en Z sobre bastidor | Clips y montantes a la losa | Escurridos en las lamas
solar | Placas solares sobre lastre | Células con sus barras, marco de aluminio, caja de conexiones | Carriles y mordazas | Polvo en el borde inferior
cabinet switchboard ups cabinet_low console rack rack2 rack3 | Armarios eléctricos y de servidores | Chapa plegada con puerta, malla perforada, equipos por unidades, cables por detrás | Bisagras, cerradura, tornillos de bastidor, prensaestopas | Dedos junto al tirador, polvo arriba
hatch | Trampilla de cubierta | Tapa de chapa con aislante y brazo | Bisagras, candado y zócalo impermeabilizado | Óxido en las bisagras
tray | Bandeja portacables | Chapa perforada con cables atados | Varilla roscada y perfil | Polvo sobre los cables
bench bench_long | Banco urbano | Listones con canto redondeado; bloque de granito serrado con tarima | Pernos a patas de fundición; anclaje oculto | Barniz perdido en el asiento, suciedad entre listones
tree_old tree_young tree_young2 tree_young3 | Arce de patio y árbol de calle | Tronco con raíces y ramas en tres órdenes, hojas CC0 en racimos | Tutores con cincha y alcorque de fundición | Corteza agrietada, hojas de dos tonos
shrub shrub_b shrub_c shrub_low hedge grasses meadow monstera | Arbustos, seto y herbáceas | Tallos y hojas sueltas, normales de la copa | Brotan de la tierra | Variación por hoja, puntas secas
planter planter_b planter_c planter_box planter_low | Jardineras | Hormigón de paredes gruesas, cajón de lamas, terrazo con albardilla | Patas, tornillos en las lamas, desagüe | Cal y tierra en el borde, musgo
pot pot_sword pot_fig pots jars | Macetas y tinajas de fermentar | Torno con grosor, plato y sustrato; esmalte con bandas | Apoyan en su plato o en ladrillos | Cerco de cal, esmalte saltado
lamp_post | Farola | Fuste con registro, brazo y luminaria con óptica | Placa con cuatro pernos | Base salpicada
bollard cone fence debris_net | Bolardo, cono, valla y red de obra | Goma con lastre, tubo curvado, lamas; red de plástico colgada | Base o pies cruzados, bridas | Rozaduras, bandas sucias
fence_wood | Valla de madera | Tablas desiguales con testa | Clavos a dos travesaños | Agrisada, clavos con óxido
bin | Papelera de reciclaje | Chapa con bocas abiertas y bolsa dentro | Puerta con bisagra y cierre | Roces en las bocas
sign_stand | Caballete | Dos marcos con lámina | Bisagra y cadena | Cantos pelados
extinguisher | Extintor de polvo de 3,3 kg | Cuerpo embutido, válvula, manómetro, manguera, soporte | Rosca, precinto, gancho a pared | Roce en la base
sign_gallery sign_court sign_data sign_clinic sign_works sign_cafe shop_books shop_bread shop_glasses shop_paper shop_flowers | Rótulos de fachada y de tienda | Cajón de aluminio, letras en relieve, luz por dentro | Escuadras y cable a la pared | Escurridos bajo el cajón
hang_info hang_exit hang_stairs hang_store hang_rest hang_wait hang_server | Señales colgadas | Perfil de aluminio con dos caras retroiluminadas | Cables de acero con tensores | Polvo encima
label_volt label_keep label_safety label_works poster_a poster_b poster_c notices directory queue clock led_safe led_server | Placas, carteles, tablones, pantallas y reloj | Chapa troquelada; marco con vidrio; corcho con papeles; caja con visera | Tornillos, separadores, chinchetas | Papel combado, huellas en el vidrio
paint_arrow paint_hazard paint_exit paint_stairs paint_info paint_works paint_ring paint_cross | Pintura vial y de obra | Plantilla sobre el suelo | Pintada | Gastada por el paso
bakery vitrine cafe_bar | Mostradores de vidrio y barra de café | Vidrio con canto, bastidor, estantes con género; cafetera con grupos y lanza | Bisagras, tornillos de regulación | Huellas en el vidrio
cafe_set cafe_set2 cafe_set3 chair floor_table desk seats reception sofa sofa2 sofa3 | Mesas, sillas, bancadas, mostrador y sofás | Contrachapado curvado, tubo doblado, tablero con canto; espuma con costuras y ribete | Tornillos, tapones, zapatas | Asientos hundidos, cantos gastados
rail shelf_low table_goods sideboard kitchen steel_shelf | Expositores y muebles | Ropa con pliegues en perchas; libros y cajas distintos; tablero chapado | Excéntricas, ranuras de montante con ganchos | Baldas combadas, cantos rozados
bed medicine drip folding lockers | Material de clínica | Camilla articulada, carro de cajones, gotero, biombo, taquillas | Ruedas con freno, bisagras, cierres | Rozaduras a la altura de las ruedas
vending | Máquina expendedora | Vidrio con género en espirales, teclado, recogida | Bisagra lateral, zócalo | Golpes en el zócalo
workbench drill lathe_machine bridge_crane | Taller | Tornillo de banco, herramienta en su panel; fundición con guías y volantes; puente con polipasto | Pernos al suelo, carriles | Aceite, pintura saltada en los cantos
drum drum2 drum3 drum_cable crate crate2 crate3 pallet pallet_goods | Bidones, bobinas, cajas y palés | Chapa con dos nervios y tapones; duelas; tablas clavadas; cartón con cinta y film | Clavos, flejes, pernos | Abolladuras, óxido en el borde, testas abiertas
lamp_line lamp_pendant lamp_pendant2 lamp_pendant3 lamp_bay lamp_bay2 lamp_bay3 lantern sprinklers | Luminarias y rociadores | Perfil extruido, pantalla con grosor y bombilla, campana con disipador, papel sobre aros; tubo ranurado | Florón, cable, cadena o varilla | Polvo en la campana
scaffold formwork strut tubes rebar cement mixer barrow buckets flood generator site_hut crane | Medios de obra | Tubo con grapas, tablero fenólico, puntal telescópico, tubo de PVC con copa, barra corrugada, sacos cosidos, hormigonera, grupo, caseta y grúa torre | Pasadores, cuñas, alambre de atar, bulones | Lechada seca, óxido, golpes
rug rug2 mat | Alfombra de lana y felpudo | Tejido con cenefa y flecos; costillas en marco de goma | Apoyan por su peso | Ondulación leve
"""


def main():
    rows, seen = [], set()
    for line in SHEETS.strip().splitlines():
        names, thing, parts, joints, wear = [x.strip() for x in line.split('|')]
        names = [n for n in names.split() if (LIST/f'{n}.json').exists()]
        seen |= set(names)
        rows += ['', f'### {thing}', '', f'- **Piezas y fabricación:** {parts[0].lower()+parts[1:]}.', f'- **Juntas y anclaje:** {joints[0].lower()+joints[1:]}.', f'- **Desgaste:** {wear[0].lower()+wear[1:]}.', '',
                 '| Prop | Ancho × alto × fondo (m) | Triángulos por nivel | Mapa propio |', '|---|---|---|---|']
        for n in names:
            i = json.loads((LIST/f'{n}.json').read_text('utf8'))
            size = ' × '.join(f'{b-a:.2f}'.replace('.', ',') for a, b in zip(i['low'], i['high']))
            own = max(i.get('textures') or [0])
            rows.append(f"| {n} | {size} | {' / '.join(f'{t:,}'.replace(',', '.') for t in i['triangles'])} | {f'{own} px' if own else 'capas comunes'} |")
    left = {p.stem for p in LIST.glob('*.json')}-seen-{'studio', 'stain'}
    assert not left, left
    (ROOT/'docs/haneul/FICHAS.md').write_text('# Fichas de los props\n\nGeneradas por `tools/haneul/sheets.py`. Las medidas son las del modelo exportado; las piezas salen de cómo es el objeto real.\n'+'\n'.join(rows)+'\n', 'utf8')
    print(len(seen), 'props')


if __name__ == '__main__':
    main()
