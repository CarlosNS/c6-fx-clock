#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "app.h"
#include "esp_log.h"
#include "esp_random.h"
#include "fx.h"
#include "gfx.h"
#include "settings.h"

const fx_t fx_list[FX_COUNT] = {
    {.name = "PLASMA", .res = FX_NATIVE, .enter = plasma_enter, .render = plasma_render,
     .label = "Plasma", .group = FX_G_EFFECTS, .hint = "Arrastra para remover el plasma",
     .desc = "Plasma de colores en movimiento continuo, con la hora en grande sobre un panel translúcido."},
    {.name = "CUBO 3D", .res = FX_WIDE, .enter = cube_enter, .render = cube_render,
     .label = "Cubo 3D", .group = FX_G_EFFECTS, .hint = "Arrastra para girar el cubo",
     .desc = "Cubo 3D iluminado que flota y da una vuelta rápida cada minuto. La hora, debajo."},
    {.name = "TUNEL", .res = FX_WIDE, .enter = tunnel_enter, .render = tunnel_render,
     .label = "Túnel", .group = FX_G_EFFECTS, .hint = "Horizontal: gira · vertical: avanza",
     .desc = "Viaje por un túnel infinito. La hora en 7 segmentos del color complementario al túnel."},
    {.name = "LAVA", .res = FX_WIDE, .enter = lava_enter, .render = lava_render,
     .label = "Lava", .group = FX_G_EFFECTS, .hint = "La bola grande sigue a tu dedo",
     .desc = "Lámpara de lava con bolas que se funden entre sí; los dígitos, oscuros con borde luminoso."},
    {.name = "VIDA", .res = FX_WIDE, .enter = life_enter, .render = life_render,
     .label = "Vida", .group = FX_G_EFFECTS, .hint = "Dibuja células con el dedo",
     .desc = "Juego de la vida de Conway: los dígitos son células inmortales y al cambiar el minuto se disuelven en la simulación."},
    {.name = "HUD", .res = FX_WIDE, .enter = hud_enter, .render = hud_render,
     .label = "HUD", .group = FX_G_GAMES,
     .desc = "Interfaz de ciencia ficción con anillo de segundos, temperatura del chip y batería en vivo; un glitch cada minuto."},
    {.name = "AVENTURA", .res = FX_WIDE, .enter = quest_enter, .render = quest_render,
     .label = "Aventura", .group = FX_G_GAMES,
     .desc = "Viaje en pixel art con parallax y un lago con reflejos. El cielo, el sol, la luna y los faroles siguen la hora real."},
    {.name = "RPG", .res = FX_WIDE, .enter = rpg_enter, .render = rpg_render,
     .label = "RPG", .group = FX_G_GAMES,
     .desc = "Batalla estilo JRPG clásico: las barras de turno marcan los segundos y cada minuto se lanza un hechizo con la hora como daño."},
    {.name = "ESTRELLADA", .res = FX_WIDE, .enter = starry_enter, .render = starry_render,
     .label = "Estrellada", .group = FX_G_ART,
     .desc = "La noche estrellada (Van Gogh, 1889) animada: cielo de pinceladas en remolino, halos que laten y ciprés al viento."},
    // 9: retired (WiFi, removed for good on 2026-12-03 with the Wi-Fi itself). The number stays taken.
    {.name = "RETIRED", .retired = true, .label = "", .desc = ""},
    // 10: retired (El grito, removed for good on 2026-11-07). The number stays taken.
    {.name = "RETIRED", .retired = true, .label = "", .desc = ""},
    {.name = "EARTHRISE", .res = FX_WIDE, .enter = earthrise_enter, .render = earthrise_render,
     .label = "Earthrise", .group = FX_G_ART,
     .desc = "La foto del Apolo 8 (1968): la Tierra en 3D, con continentes y nubes que giran, saliendo sobre la Luna."},
    {.name = "SAKURA", .res = FX_WIDE, .enter = sakura_enter, .render = sakura_render,
     .label = "Sakura", .group = FX_G_NATURE,
     .desc = "Cerezo en flor junto a un estanque: pétalos que caen revoloteando y ondas donde tocan el agua."},
    {.name = "SYNTHWAVE", .res = FX_WIDE, .enter = synth_enter, .render = synth_render,
     .label = "Synthwave", .group = FX_G_EFFECTS,
     .desc = "Atardecer retro de los 80: sol a franjas, rejilla de neón, palmeras y números cromados."},
    {.name = "COLOSO", .res = FX_NATIVE, .opts = "co", .enter = coloso_enter, .render = coloso_render,
     .label = "Coloso", .group = FX_G_CLOCKS, .hint = "Pon el dedo en el hilo de arena: se aparta, pero no se detiene",
     .desc = "Un hombre mira un reloj de arena tan grande que no cabe en la pantalla. La arena tarda una hora en caer y, al completarse, una sombra lo cubre todo y vuelve a empezar."},
    {.name = "ENGRANAJES", .res = FX_WIDE, .enter = gears_enter, .render = gears_render,
     .label = "Engranajes", .group = FX_G_CLOCKS,
     .desc = "Dentro de una torre del reloj gótica: engranajes enormes que avanzan a tirones cada segundo, cadenas, péndulo y luz de luna por el ventanal."},
    // 16: retired (Acuario, removed for good on 2026-11-07). The number stays taken.
    {.name = "RETIRED", .retired = true, .label = "", .desc = ""},
    {.name = "LLUVIA", .res = FX_WIDE, .enter = rain_enter, .render = rain_render,
     .label = "Lluvia", .group = FX_G_NATURE,
     .desc = "Gotas que resbalan por el cristal sobre una ciudad desenfocada; la hora en neón que parpadea."},
    {.name = "AGUJERO NEGRO", .res = FX_WIDE, .enter = blackhole_enter, .render = blackhole_render,
     .label = "Agujero negro", .group = FX_G_NATURE,
     .desc = "Disco de acreción con efecto Doppler y lente gravitatoria; las estrellas del fondo se curvan alrededor."},
    {.name = "GOL", .res = FX_WIDE, .enter = goal_enter, .render = goal_render,
     .label = "Gol", .group = FX_G_GAMES,
     .desc = "Jugada de fútbol en 16 bits: regate, salto sobre una entrada, gol por la escuadra y celebración. La hora, en el marcador."},
    // 20: retired (Cuento, removed for good on 2026-11-07). The number stays taken.
    {.name = "RETIRED", .retired = true, .label = "", .desc = ""},
    {.name = "TIEMPO", .res = FX_WIDE, .enter = weather_enter, .render = weather_render,
     .label = "Tiempo", .group = FX_G_CLOCKS, .opts = "wx",
     .desc = "Esfera analógica minimalista con el tiempo actual de tu ciudad: temperatura, máxima y mínima, y un icono animado."},
    {.name = "CLASICO", .res = FX_WIDE, .enter = classic_enter, .render = classic_render,
     .label = "Clásico", .group = FX_G_CLOCKS, .opts = "cl",
     .desc = "Reloj de vestir rectangular de estilo Art Déco: caja de metal pulido, esfera sunburst del color que elijas con reflejos que se mueven, agujas doradas, fecha a las 3 y pequeño segundero a las 6 que late 8 veces por segundo."},
    {.name = "FERIA DE SEVILLA", .res = FX_WIDE, .enter = feria_enter, .render = feria_render,
     .label = "Feria de Sevilla", .group = FX_G_CLOCKS,
     .desc = "Cuenta atrás hasta el alumbrado de la Feria de Abril de Sevilla, con portada de bombillas, farolillos y lunares; durante la Feria, fuegos artificiales."},
    {.name = "ONIX", .res = FX_NATIVE, .opts = "ox", .enter = onix_enter, .render = onix_render,
     .label = "Ónix", .group = FX_G_CLOCKS,
     .desc = "Analógica minimalista para AMOLED: negro puro con los píxeles apagados, índices finos, agujas cálidas y una estela de luz que recorre la minutería marcando los segundos. Se desplaza un poco cada minuto para cuidar la pantalla."},
    {.name = "DISFRUTA", .res = FX_WIDE, .enter = relax_enter, .render = relax_render,
     .label = "Disfruta", .group = FX_G_NATURE,
     .desc = "Tiempo libre: un prado al atardecer con la hierba y el árbol mecidos por el viento. Sin hora, solo «Disfruta»."},
    {.name = "EL ESCULTOR", .res = FX_NATIVE, .enter = sculpt_enter, .render = sculpt_render,
     .label = "El escultor", .group = FX_G_CLOCKS,
     .desc = "Tus pasos de hoy esculpen la estatua de un atleta vencedor, en un templo al estilo de las vasijas griegas: la figura sale de la piedra cada 10 % del objetivo y al cumplirlo luce su corona de oro mientras el escultor descansa."},
    {.name = "TRUENO Y PELUCHES", .res = FX_WIDE, .enter = metal_enter, .render = metal_render,
     .label = "Trueno y peluches", .group = FX_G_ART,
     .desc = "Un día de un guitarrista de thrash metal en pixel art: dormido con su peluche rosa, café al amanecer, la afinación, el garaje, la furgoneta de gira, el concierto y la pizza. La escena cambia con la hora."},
    {.name = "MIS ESFERAS", .res = FX_NATIVE, .enter = custom_enter, .render = custom_render,
     .label = "Mis esferas", .group = -1,  // not in the grid: the app lists the custom faces apart
     .desc = "La esfera personalizada que hayas elegido en la app: tu imagen o GIF de fondo y la hora a tu gusto."},
    {.name = "DUNAS", .res = FX_NATIVE, .opts = "dn", .enter = dunes_enter, .render = dunes_render,
     .label = "Dunas", .group = FX_G_EFFECTS, .hint = "Pasa el dedo para iluminar la arena; toca para lanzar una onda",
     .desc = "Un desierto de puntos de luz sobre negro, con dunas que avanzan despacio. La hora flota en el cielo, hecha también de puntos."},
    {.name = "MARIPOSA", .res = FX_NATIVE, .opts = "lz", .enter = lorenz_enter, .render = lorenz_render,
     .label = "Mariposa", .group = FX_G_EFFECTS, .hint = "Arrastra para girar la figura; toca para lanzar otra partícula (el efecto mariposa)",
     .desc = "Una partícula de luz sigue las ecuaciones del caos de Lorenz y dibuja en 3D sus dos alas, girando despacio sobre negro. Cada hora empieza de nuevo."},
    {.name = "CORRIENTE", .res = FX_NATIVE, .opts = "cr", .enter = flow_enter, .render = flow_render,
     .label = "Corriente", .group = FX_G_EFFECTS, .hint = "Arrastra para crear un remolino; toca para soltar un puñado de partículas",
     .desc = "Miles de partículas siguen las corrientes de un campo de ruido y dejan trazos finos de luz sobre negro, como seda o humo. La hora aparece tejida en el propio flujo."},
    {.name = "GLOBOS", .res = FX_NATIVE, .opts = "gl", .enter = balloons_enter, .render = balloons_render,
     .label = "Globos", .group = FX_G_NATURE, .hint = "Toca un globo para explotarlo; arrastra para soplar viento",
     .desc = "Un cielo de verdad que cambia con la hora del día y globos de colores que suben por delante y por detrás de la hora. A la hora en punto, una suelta grande."},
    {.name = "CALEIDOSCOPIO", .res = FX_NATIVE, .opts = "kl", .enter = kaleido_enter, .render = kaleido_render,
     .label = "Caleidoscopio", .group = FX_G_ART, .hint = "Arrastra en círculo para girar el tubo; toca para agitar las piezas",
     .desc = "Esquirlas de cristal, oro o nácar dentro de un tubo, multiplicadas por espejos sobre negro puro. Gira la muñeca y las piezas caen; cada minuto forma su propio mandala."},
    {.name = "GATO DE TINTA", .res = FX_WIDE, .enter = tinta_enter, .render = tinta_render,
     .label = "Gato de tinta", .group = FX_G_ART, .hint = "Toca al gato para acariciarlo, o el fondo para que mire ahí",
     .desc = "Un gato negro dibujado a tinta sobre amarillo: curiosea, juega y a veces tira un número de la hora. De 21:00 a 07:00 duerme sobre negro puro."},
};

const char *const fx_group_names[FX_G_COUNT] = {"Efectos", "Videojuegos", "Arte", "Naturaleza y espacio", "Relojes y útiles"};

uint8_t fx_scratch[FX_SCRATCH_SIZE];
static int s_scratch_owner = -1;

int fx_covered;

bool fx_scratch_claim(int owner_id)
{
    if (s_scratch_owner == owner_id) return true;
    s_scratch_owner = owner_id;
    return false;
}

int clock_draw_stacked(uint16_t *fb, const font_t *f, int y, int gap, uint16_t fill, uint16_t outline, int mode)
{
    char hh[3] = "--", mm[3] = "--";
    if (g_now.valid) {
        snprintf(hh, sizeof(hh), "%02d", clock_display_hour());
        snprintf(mm, sizeof(mm), "%02d", g_now.m);
    }
    font_draw(fb, f, (g_lcd_w - font_width(f, hh, 0)) / 2, y, hh, 0, fill, outline, mode);
    y += f->h + gap;
    font_draw(fb, f, (g_lcd_w - font_width(f, mm, 0)) / 2, y, mm, 0, fill, outline, mode);
    return y + f->h;
}

void clock_draw_row(uint16_t *fb, const font_t *f, int y, int spacing, uint16_t fill, uint16_t outline, int mode)
{
    char buf[8];
    clock_hhmm(buf, !g_now.valid || g_now.ms < 500);
    // Measure with the colon so the digits do not jump when it blinks
    char ref[8] = "00:00";
    int x = (g_lcd_w - font_width(f, ref, spacing)) / 2;
    font_draw(fb, f, x, y, buf, spacing, fill, outline, mode);
}

void clock_draw_seconds_bar(uint16_t *fb, int x, int y, int w, int h, uint16_t fg, uint16_t bg)
{
    if (!g_app.show_secs || !g_now.valid) return;
    gfx_fill_rect(fb, x, y, w, h, bg);
    gfx_fill_rect(fb, x, y, (int)(w * g_now.minute_ms / 60000), h, fg);
}

void clock_row_grad(uint16_t *fb, const font_t *f, int cx, int y, int spacing, uint16_t top, uint16_t bottom,
                    uint16_t outline, int shadow)
{
    char buf[8];
    clock_hhmm(buf, !g_now.valid || g_now.ms < 500);
    font_draw_grad(fb, f, cx - font_width(f, "00:00", spacing) / 2, y, buf, spacing, top, bottom, outline, shadow);
}

void clock_date_str(char *buf)
{
    if (!g_now.valid) {
        sprintf(buf, "%s", g_app.lang ? "NO TIME" : "SIN HORA");
        return;
    }
    sprintf(buf, "%s %d %s", clock_wday_name(g_now.wday), g_now.day, clock_month_name(g_now.mon));
}

int16_t sin_q14[1024];
uint8_t sin_u8[256];
static uint32_t s_rng;

void fx_common_init(void)
{
    // FX_COUNT and the list must agree: a missing entry would be a NULL render at runtime
    for (int i = 0; i < FX_COUNT; i++) {
        if (fx_list[i].retired) continue;
        if (!fx_list[i].render || !fx_list[i].enter || !fx_list[i].label || !fx_list[i].desc) {
            ESP_LOGE("fx", "fx_list[%d] is incomplete", i);
            abort();
        }
    }
    for (int i = 0; i < 1024; i++) sin_q14[i] = (int16_t)lroundf(sinf(i * 6.2831853f / 1024) * 16384);
    for (int i = 0; i < 256; i++) sin_u8[i] = (uint8_t)(127.5f + 127.5f * sinf(i * 6.2831853f / 256));
    s_rng = esp_random() | 1;
}

int fx_next(int from)
{
    for (int k = 1; k <= FX_COUNT; k++) {
        int n = (from + k) % FX_COUNT;
        if (!fx_list[n].retired && (n != FX_CUSTOM || g_app.cust > 0)) return n;  // Mis esferas: only with one chosen
    }
    return 0;
}

int fx_prev(int from)
{
    for (int k = 1; k <= FX_COUNT; k++) {
        int n = (from - k + FX_COUNT) % FX_COUNT;
        if (!fx_list[n].retired && (n != FX_CUSTOM || g_app.cust > 0)) return n;  // Mis esferas: only with one chosen
    }
    return 0;
}

int fx_order(face_ref_t *out, bool fresh)
{
    int n = 0;
    for (int g = 0; g < FX_G_COUNT; g++)
        for (int i = 0; i < FX_COUNT; i++)
            if (!fx_list[i].retired && fx_list[i].group == g) out[n++] = (face_ref_t){i, 0, fx_list[i].label};
    const int *ids;
    const char(*names)[32];
    int nc = 0;
    if (fresh) {
        static int fids[24];
        static char fnames[24][32];
        nc = custom_list(fids, fnames, 24);  // also refreshes the remembered list
        ids = fids, names = (const char(*)[32])fnames;
    } else {
        nc = custom_list_cached(&ids, &names);
    }
    for (int k = 0; k < nc && n < FX_ORDER_MAX; k++) out[n++] = (face_ref_t){FX_CUSTOM, ids[k], names[k]};
    return n;
}

const char *fx_step(int dir)
{
    static face_ref_t list[FX_ORDER_MAX];
    int n = fx_order(list, false);
    if (!n) return "";
    int cur = -1;
    for (int k = 0; k < n; k++)
        if (list[k].fx == g_app.fx && (g_app.fx != FX_CUSTOM || list[k].cust == g_app.cust)) cur = k;
    int k = cur < 0 ? (dir > 0 ? 0 : n - 1) : ((cur + (dir > 0 ? 1 : -1)) % n + n) % n;
    if (list[k].fx == FX_CUSTOM) {
        if (g_app.cust != list[k].cust) settings_set("cust", list[k].cust);
        g_app.fx = FX_CUSTOM;
        custom_prefetch_around();
        return list[k].name;
    }
    g_app.fx = list[k].fx;
    custom_prefetch_around();  // the custom faces next to this one, so the next swipe finds them ready
    return fx_list[list[k].fx].name;
}

uint32_t fx_rand(void)
{
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng;
}

uint16_t hsv565(uint8_t h, uint8_t s, uint8_t v)
{
    if (s == 0) return rgb565(v, v, v);
    uint8_t region = h / 43;
    uint8_t rem = (h - region * 43) * 6;
    uint8_t p = (v * (255 - s)) >> 8;
    uint8_t q = (v * (255 - ((s * rem) >> 8))) >> 8;
    uint8_t t = (v * (255 - ((s * (255 - rem)) >> 8))) >> 8;
    switch (region) {
    case 0: return rgb565(v, t, p);
    case 1: return rgb565(q, v, p);
    case 2: return rgb565(p, v, t);
    case 3: return rgb565(p, q, v);
    case 4: return rgb565(t, p, v);
    default: return rgb565(v, p, q);
    }
}
