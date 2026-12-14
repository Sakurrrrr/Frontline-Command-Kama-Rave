using System;
partial class Card{
 public const int Count=48;
 public static int Kind(int i){return i%24/3;}
 public static int Index(int k,int column){return k*3+column%3+24*(column/3);}
 public static string[] brief={
 "Расширяет область видимости вокруг группы.",
 "Поставляется с отдельным транспортом.",
 "Высокая прочность, медленное движение.",
 "Большой радиус действия, малая прочность.",
 "Автоматически восстанавливает союзников.",
 "Перевозит один отряд пехоты.",
 "Пересекает реку без замедления. Не захватывает.",
 "Быстро меняет позицию. Не захватывает сектора."};
 static readonly string[][] designations={
 new[]{
 "Разведдозор|Разведвзвод|Разведрота|Патруль|Дозор|Разведгруппа",
 "Стрелки|Мотострелки|Гренадеры|Егеря|Гвардейцы|Десантники",
 "Танк. взвод|Танк. рота|Танк. батальон|Танк. полк|Гв. танкисты|Танк. бригада",
 "Батарея|Дивизион|Артполк|Гв. батарея|Артбригада|Артгруппа",
 "Мастерская|Ремвзвод|Ремрота|Техпомощь|Рембат|Эвакуация",
 "КАМАЗ-4310|КАМАЗ-43118|КАМАЗ-5320|КАМАЗ-53212|КАМАЗ-65117|КАМАЗ-5350",
 "Верт. звено|Верт. отряд|Эскадрилья|Верт. полк|Санавиация|Авиаотряд",
 "Авиазвено|Авиаполк|Гв. авиаполк|Авиагруппа|Авиадивизия|Авиабригада"},
 new[]{
 "Розвідка|Дозор ЗСУ|Розвідрота|Патруль ЗСУ|Розвідвзвод|Розвідгрупа",
 "Стрільці|Мотопіхота|Морпіхи|Єгері|Десантники|Гірська піхота",
 "ТВ ЗСУ|ТР ЗСУ|Танк. батальйон|ОТБр|Танкісти|ТП ЗСУ",
 "Батарея|Дивізіон|Артбригада|Артполк ЗСУ|Артгрупа|Артилеристи",
 "Майстерня|Ремвзвод ЗСУ|Ремрота ЗСУ|Рембат ЗСУ|Техдопомога|Евакуація",
 "КрАЗ-255Б|КрАЗ-260|КрАЗ-6322|КрАЗ-5233|КрАЗ-65032|КрАЗ-6510",
 "Ланка АА|Загін АА|ОБрАА|Ескадрилья|Авіазагін|Полк АА ЗСУ",
 "Авіаланка|Авіаполк|Авіабригада|Авіагрупа|Авіація ПС|Авіадивізія"},
 new[]{
 "Дозор|Разведвзвод|Разведрота|Разведбат|Патруль|Разведгруппа",
 "Мотострелки|ВДВ|Морпехи|Парашютисты|ДШБ|Горные стрелки",
 "Танк. взвод|Танк. рота|Танк. батальон|Танк. полк|Танк. бригада|Танк. дивизия",
 "Артбатарея|Дивизион|Артполк|Артбригада|Артгруппа|Гв. дивизион",
 "Мастерская|Ремвзвод|Ремрота|Рембат|Эвакуация|Техпомощь",
 "Урал-375Д|Урал-4320|Урал-5557|КАМАЗ-4310|КАМАЗ-5350|КАМАЗ-43118",
 "Звено АА|Отряд АА|Полк АА|Эскадрилья|Бригада АА|Санавиация",
 "Авиазвено|Авиаполк|Гв. авиаполк|Авиагруппа|Авиадивизия|Авиабаза"},
 new[]{
 "Scouts|Cav Scouts|Cavalry|Recon Platoon|Recon Troop|Pathfinders",
 "Riflemen|Rangers|Marines|Airborne|Air Assault|Mountain",
 "1st Armor|32nd Armor|37th Armor|66th Armor|67th Armor|68th Armor",
 "Field Artillery|1st FA|7th FA|10th FA|16th FA|41st FA",
 "Maintenance|Recovery|Field Repair|Support Co.|Workshop|Service Co.",
 "M35A2|M54A2|M813|M814|M923|M939",
 "Air Cavalry|1st Aviation|3rd Aviation|4th Aviation|10th Aviation|101st Aviation",
 "1st FW|4th FW|20th FW|31st FW|48th FW|52nd FW"},
 new[]{
 "Spähtrupp|Aufklärer|Spähzug|Spähkompanie|Heeresaufkl.|Fernspäher",
 "Jäger|Grenadiere|Gebirgsjäger|Fallschirmjäger|PzGrenadier|Wachbataillon",
 "PzBtl 93|PzBtl 104|PzBtl 203|PzBtl 363|PzBtl 393|PzBtl 414",
 "Artillerie|Batterie|ArtBtl 131|ArtBtl 295|ArtBtl 345|ArtLehrBtl",
 "Werkstatt|Bergezug|Instandsetzung|InstZug|InstKp|Logistik",
 "MAN KAT 1|MAN 5t|MAN 7t|MAN 10t|Unimog U1300L|Unimog U5000",
 "Heeresflieger|THR 10|THR 30|HTG 64|Luftrettung|Flugstaffel",
 "TaktLwG 31|TaktLwG 33|TaktLwG 51|TaktLwG 71|TaktLwG 73|TaktLwG 74"},
 new[]{
 "Éclaireurs|Hussards|Dragons|Spahis|Patrouille|Reconnaissance",
 "Fusiliers|Légionnaires|Chasseurs|Alpins|Parachutistes|Marsouins",
 "1er Chasseurs|4e Chasseurs|1er Spahis|5e Dragons|12e Cuirs|501e RCC",
 "1er RA|3e RAMa|11e RAMa|35e RAP|40e RA|93e RAM",
 "Atelier|Dépannage|Maintenance|Matériel|Soutien|Réparation",
 "Renault TRM|TRM 2000|TRM 4000|TRM 10000|GBC 180|Berliet GBC 8",
 "1er RHC|3e RHC|5e RHC|4e RHFS|ALAT|Escadrille",
 "EC 1/2|EC 2/5|EC 1/4|EC 2/4|EC 3/30|EC 2/30"},
 new[]{
 "Zwiadowcy|Rozpoznanie|Patrol|Zwiad|Ułani|Szwoleżerowie",
 "Strzelcy|Piechota|Podhalańczycy|Spadochroniarze|Kawaleria|Desant",
 "1 BPanc|10 BKPanc|34 BKPanc|11 DKPanc|Batalion czołgów|Pancerni",
 "Artyleria|Bateria|Dywizjon|Pułk artylerii|Brygada art.|Artylerzyści",
 "Warsztat|Remont|Ewakuacja|Obsługa|Naprawa|Logistyka",
 "Star 266|Star 660|Star 944|Jelcz 442.32|Jelcz P662|Jelcz P862",
 "Lotnictwo WL|1 BLWL|25 BKPow|Eskadra|Dywizjon lot.|Śmigłowce",
 "1 SLT|2 SLT|31 BLT|32 BLT|22 BLT|23 BLT"}};
 static string Unique(int army,string name){
 for(int other=army+1;other<designations.Length;other++)foreach(string row in designations[other])
 if(Array.IndexOf(row.Split('|'),name)>=0)return name+new[]{" РТ"," ЗСУ"," РФ"," US"," DE"," FR"," PL"}[army];
 return name;}
 static string[] Names(int army){
 var names=new string[Count];
 for(int k=0;k<8;k++){
 var row=designations[army][k].Split('|');
 if(row.Length!=6)throw new InvalidOperationException("Roster");
 for(int j=0;j<6;j++)names[Index(k,j)]=Unique(army,row[j]);}
 return names;}
}





partial class Card{
 public string fullName,transport;
 // Captions transcribed from the user's deck reference. Stats remain those of the game.
 static readonly string[] referenceTitles={
 "BRDM-2|RAZVEDKA|DOZOR|SPETSNAZ GRU|PATRUL|RAZVEDBAT",
 "VDV '90|SPETSNAZ|MORSKAYA PEKH.|MOTOSTRELKI|VDV|GORN. STRELKI",
 "T-72BU|T-64B|T-80B|T-80U|T-80BV|GV. TANKISTY",
 "2K22 TUNGUSKA-M|MT-LB VASILEK|BM-30 SMERCH|9K37 BUK-M1|ARTGRUPPA|GV. DIVIZION",
 "URAL-375D|URAL-4320|BMD-2K|REMBAT|EVAKUATSIYA|TEKHPOMOSHCH",
 "URAL-375D T|URAL-4320 T|URAL-5557|KAMAZ-4310|KAMAZ-5350|KAMAZ-43118",
 "KA-50 AKULA|MI-28|MI-24VP|MI-2|VERTOLETY|SANAVIA",
 "SU-27PU|MIG-25BM|IL-102|YAK-38M|AVIADIVIZIYA|AVIABAZA"};
 static readonly string[] liftNames={"BMD-1","BTR-70","BTR-80A","BTR-60PB","BMD-2K","URAL-4320"};
 public bool Matches(string query){
 return string.IsNullOrEmpty(query)||name.IndexOf(query,StringComparison.OrdinalIgnoreCase)>=0||
 oldName.IndexOf(query,StringComparison.OrdinalIgnoreCase)>=0||fullName.IndexOf(query,StringComparison.OrdinalIgnoreCase)>=0||
 (transport!=null&&transport.IndexOf(query,StringComparison.OrdinalIgnoreCase)>=0);}
 static void Captions(int army){
 for(int k=0;k<8;k++){
 var reference=referenceTitles[k].Split('|');
 for(int j=0;j<6;j++){
 var card=all[army,Index(k,j)];
 card.oldName=aliases[army].Split('|')[card.id];card.fullName=card.name;
 card.name=army==2?reference[j]:card.name.ToUpperInvariant();
 if(k==1)card.transport=army==2?liftNames[j]:designations[army][5].Split('|')[j].ToUpperInvariant();
 }}}
}
partial class Card{
 string oldName;
 static readonly string[] aliases={
 "Чулпан|Ак Барс|Каракош|Ялкын|Батыр|Алпамыш|Тулпар|Булгар|Камал|Дулкын|Яшен|Күк күкрәү|Идел|Чишмә|Казан|Болын|Кәрван|Чаллы|Канат|Карлыгач|Бөркет|Очкын|Тайфун|Йолдыз|Нур|Күз|Аучы|Дуслык|Ирек|Сакчы|Калкан|Манара|Барыс|Ук|Кояш|Давыл|Тамчы|Саба|Чулман|Арба|Бурантау|Тау|Таң|Тургай|Аккош|Җил|Күк|Офык",
 "Промінь|Сокіл|Буревій|Степ|Варта|Козаки|Тур|Бастіон|Кремінь|Гомін|Грім|Зорепад|Роса|Майстер|Дніпро|Шлях|Віз|Обрій|Ластівка|Крило|Шуліка|Імпульс|Світанок|Сузір’я|Слід|Далечінь|Маяк|Ліс|Кручі|Оберіг|Криця|Брила|Мур|Хвиля|Блиск|Злива|Верба|Джерело|Промінчик|Чумаки|Поділ|Кряж|Луг|Чайка|Вихор|Серпень|Сяйво|Небокрай",
 "Сойка|Дозор|Филин|Егеря|Рубеж|Витязи|Барс|Гранит|Исполин|Эхо|Раскат|Буран|Исток|Артель|Урал|Брод|Караван|Перевал|Стриж|Кречет|Коршун|Иней|Восход|Зенит|Пеленг|Тропа|Орион|Роща|Ратники|Оплот|Кварц|Утёс|Монолит|Гул|Сполох|Метель|Кедр|Родник|Ладога|Путь|Вектор|Алтай|Рассвет|Чиж|Сапсан|Волна|Радуга|Космос",
 "Wisp|Kestrel|Pathfinder|Trailblazers|Ridge Guard|Ironclads|Puma|Kodiak|Colossus|Comet|Tempest|Avalanche|Patch|Atlas|Lifeline|Relay|Porter|Summit|Swift|Harrier Bay|Osprey Hill|Arc|Solstice|Polaris|Beacon|Trail|Sentry|Outriders|Redwoods|Rampart|Quartz|Badger|Monarch|Spark|Cyclone|Tundra|Spruce|Anchor|Haven|Pony|Convoy|Highland|Lark|Raven|Condor|Flare|Equinox|Nimbus",
 "Fink|Luchsrot|Seeadler|Waldläufer|Wache|Eisenbund|Keiler|Basalt|Bergwall|Funke|Donner|Nordwind|Quelle|Werkstatt|Eiche|Pfad|Hafen|Gipfel|Segler|Falke|Adler|Licht|Morgen|Zenit|Spur|Blick|Späher|Forst|Trupp|Hüter|Schiefer|Fels|Koloss|Blitz|Sturm|Wolke|Tanne|Brücke|Werft|Wagen|Kurier|Höhe|Lerche|Rabe|Schwan|Stern|Komet|Himmel",
 "Éclair|Aigrette|Horizon|Voltigeurs|Gardiens|Rempart|Fauve|Rocher|Béhémoth|Étoile|Orage|Mistral|Relais|Atelier|Secours|Sentier|Courrier|Sommet|Alouette|Plume|Aigle|Lueur|Aurore|Zénith|Trace|Veille|Phare|Bois|Marcheurs|Bastide|Silex|Grès|Citadelle|Onde|Foudre|Nuage|Pin|Abri|Rivière|Route|Cortège|Colline|Cygne|Corbeau|Azur|Halo|Soleil|Cosmos",
 "Iskra|Jastrząb|Widmo|Tropiciele|Straż|Husaria|Ryś|Żubr|Twierdza|Fala|Burza|Zamieć|Źródło|Kuźnia|Most|Szlak|Tabor|Szczyt|Jaskółka|Skrzydło|Orzeł|Blask|Świt|Gwiazda|Ślad|Patrol|Latarnia|Las|Gwardia|Opoka|Krzemień|Skała|Bastion|Huk|Piorun|Chmura|Sosna|Przystań|Wisła|Wóz|Kurier PL|Wzgórze|Mewa|Kruk|Łabędź|Promyk|Kometa|Niebo"};
}

