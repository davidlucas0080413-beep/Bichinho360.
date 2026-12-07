/* Bichinho virtual original para Xbox 360 (libxenon) */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <xenos/xenos.h>
#include <console/console.h>
#include <input/input.h>
#include <usb/usbmain.h>
#include <ppc/timebase.h>
#include <xenon_soc/xenon_power.h>

static int fome = 80, alegria = 80, energia = 80, moedas = 10;

static int limitar(int v)
{
    if (v < 0) return 0;
    if (v > 100) return 100;
    return v;
}

static void desenhar(const char *msg)
{
    const char *rosto = "( o.o )";
    if (fome < 30 || energia < 30 || alegria < 30) rosto = "( ;_; )";
    else if (alegria > 70) rosto = "( ^o^ )";

    console_clrscr();
    printf("\n  === MEU BICHINHO ===\n\n");
    printf("        /\\_/\\\n");
    printf("       %s\n", rosto);
    printf("        > ^ <\n\n");
    printf("  Comida:  %3d\n", fome);
    printf("  Alegria: %3d\n", alegria);
    printf("  Energia: %3d\n", energia);
    printf("  Moedas:  %3d\n\n", moedas);
    printf("  A = comer (5 moedas)\n");
    printf("  X = brincar (ganha 3 moedas)\n");
    printf("  Y = dormir\n");
    printf("  B = minigames\n\n");
    printf("  %s\n", msg);
}

/* ---------- controle e utilidades ---------- */
enum { CIMA = 1, BAIXO = 2, ESQ = 4, DIR = 8, BA = 16, BB = 32, BX = 64, BY = 128 };

/* devolve apenas os botoes que acabaram de ser apertados */
static int ler(void)
{
    static struct controller_data_s c;
    static int antes = 0;
    int agora, novos;

    usb_do_poll();
    get_controller_data(&c, 0);
    agora = (c.up ? CIMA : 0) | (c.down ? BAIXO : 0) | (c.left ? ESQ : 0) |
            (c.right ? DIR : 0) | (c.a ? BA : 0) | (c.b ? BB : 0) |
            (c.x ? BX : 0) | (c.y ? BY : 0);
    novos = agora & ~antes;
    antes = agora;
    return novos;
}

static int esperar_botao(void)
{
    int b;
    while (!(b = ler())) {}
    return b;
}

static void pausa(int ms)
{
    uint64_t t = mftb();
    while (tb_diff_msec(mftb(), t) < (uint64_t)ms) ler();
}

static void premio(int m)
{
    moedas += m;
    alegria = limitar(alegria + m * 2);
}

static void fim(const char *msg, int m)
{
    premio(m);
    printf("\n  %s  +%d moedas\n  Aperte A para voltar.\n", msg, m);
    while (!(esperar_botao() & (BA | BB))) {}
}

/* ---------- 1: pegue 10 frutas que caem. B sai. */
static void minijogo(void)
{
    int cesta = 5, fruta = 3, altura = 0, pontos = 0, rodada = 0;
    int redesenhar = 1, x, y;
    uint64_t ultimo = mftb();

    while (rodada < 10) {
        int b = ler();
        if ((b & ESQ) && cesta > 0) { cesta--; redesenhar = 1; }
        if ((b & DIR) && cesta < 10) { cesta++; redesenhar = 1; }
        if (b & BB) break;

        if (tb_diff_msec(mftb(), ultimo) >= 350) {
            ultimo = mftb();
            altura++;
            if (altura >= 8) {
                if (fruta == cesta) pontos++;
                rodada++;
                altura = 0;
                fruta = (int)(mftb() % 11);
            }
            redesenhar = 1;
        }

        if (redesenhar && rodada < 10) {
            redesenhar = 0;
            console_clrscr();
            printf("\n  PEGUE AS FRUTAS   Pontos: %d   Fruta %d/10\n\n", pontos, rodada + 1);
            for (y = 0; y < 8; y++) {
                printf("  |");
                for (x = 0; x < 11; x++)
                    printf("%s", (y == altura && x == fruta) ? " O " : "   ");
                printf("|\n");
            }
            printf("  |");
            for (x = 0; x < 11; x++)
                printf("%s", x == cesta ? "\\_/" : "   ");
            printf("|\n\n  Direcional = mover   B = sair\n");
        }
    }

    fim("Fim das frutas!", pontos);
}

/* ---------- 2: corrida de carro ---------- */
static void jogo_carro(void)
{
    int pista[10], carro = 1, pontos = 0, passo = 0, x, y, b;
    uint64_t t = mftb();

    for (y = 0; y < 10; y++) pista[y] = -1;

    while (pontos < 20) {
        b = ler();
        if (b & BB) return;
        if ((b & ESQ) && carro > 0) carro--;
        if ((b & DIR) && carro < 2) carro++;

        if (b || tb_diff_msec(mftb(), t) >= (uint64_t)(350 - pontos * 8)) {
            if (tb_diff_msec(mftb(), t) >= (uint64_t)(350 - pontos * 8)) {
                t = mftb();
                if (pista[9] >= 0) pontos++;
                for (y = 9; y > 0; y--) pista[y] = pista[y - 1];
                pista[0] = (++passo % 4 == 0) ? rand() % 3 : -1;
            }
            console_clrscr();
            printf("\n  CORRIDA   Desviados: %d/20\n\n", pontos);
            for (y = 0; y < 10; y++) {
                printf("  |");
                for (x = 0; x < 3; x++) {
                    if (y == 9 && x == carro) printf(" [A] ");
                    else if (pista[y] == x) printf(" ### ");
                    else printf("     ");
                }
                printf("|\n");
            }
            printf("\n  Esquerda/Direita = mover   B = sair\n");
        }
        if (pista[9] == carro) {
            fim("Bateu!", pontos / 2);
            return;
        }
    }
    fim("Voce venceu a corrida!", 15);
}

/* ---------- 3: jogo da velha ---------- */
static int venceu(const char *t, char j)
{
    static const int l[8][3] = {{0,1,2},{3,4,5},{6,7,8},{0,3,6},
                                {1,4,7},{2,5,8},{0,4,8},{2,4,6}};
    int i;
    for (i = 0; i < 8; i++)
        if (t[l[i][0]] == j && t[l[i][1]] == j && t[l[i][2]] == j) return 1;
    return 0;
}

static void jogada_cpu(char *t)
{
    const char *quem = "OX";
    int i, k;
    /* primeiro tenta vencer, depois bloquear */
    for (k = 0; k < 2; k++)
        for (i = 0; i < 9; i++)
            if (t[i] == ' ') {
                t[i] = quem[k];
                if (venceu(t, quem[k])) { t[i] = 'O'; return; }
                t[i] = ' ';
            }
    do i = rand() % 9; while (t[i] != ' ');
    t[i] = 'O';
}

static void desenhar_velha(const char *t, int cur)
{
    int i;
    console_clrscr();
    printf("\n  JOGO DA VELHA  (voce = X)\n\n");
    for (i = 0; i < 9; i++) {
        if (i % 3 == 0) printf("   ");
        if (i == cur) printf("[%c]", t[i]);
        else printf(" %c ", t[i]);
        if (i % 3 != 2) printf("|");
        else if (i < 8) printf("\n   ---+---+---\n");
    }
    printf("\n\n  Direcional = mover  A = marcar  B = sair\n");
}

static void jogo_velha(void)
{
    char t[9];
    int cur = 4, jogadas = 0, b;

    memset(t, ' ', sizeof(t));
    for (;;) {
        desenhar_velha(t, cur);
        b = esperar_botao();
        if (b & BB) return;
        if ((b & ESQ) && cur % 3 > 0) cur--;
        if ((b & DIR) && cur % 3 < 2) cur++;
        if ((b & CIMA) && cur > 2) cur -= 3;
        if ((b & BAIXO) && cur < 6) cur += 3;
        if (!(b & BA) || t[cur] != ' ') continue;

        t[cur] = 'X';
        jogadas++;
        if (venceu(t, 'X')) { desenhar_velha(t, -1); fim("Voce venceu!", 10); return; }
        if (jogadas == 9) { desenhar_velha(t, -1); fim("Deu velha!", 3); return; }
        jogada_cpu(t);
        jogadas++;
        if (venceu(t, 'O')) { desenhar_velha(t, -1); fim("O bichinho venceu!", 1); return; }
    }
}

/* ---------- 4: jogo da memoria ---------- */
static void desenhar_memoria(const char *cartas, const int *aberta, int cur)
{
    int i;
    console_clrscr();
    printf("\n  JOGO DA MEMORIA\n\n");
    for (i = 0; i < 16; i++) {
        char v = aberta[i] ? cartas[i] : '?';
        if (i % 4 == 0) printf("   ");
        if (i == cur) printf("[%c] ", v);
        else printf(" %c  ", v);
        if (i % 4 == 3) printf("\n\n");
    }
    printf("  Direcional = mover  A = virar  B = sair\n");
}

static void jogo_memoria(void)
{
    char cartas[16], tmp;
    int aberta[16] = {0}, cur = 0, primeira = -1, pares = 0, i, j, b;

    for (i = 0; i < 16; i++) cartas[i] = 'A' + i / 2;
    for (i = 15; i > 0; i--) {
        j = rand() % (i + 1);
        tmp = cartas[i]; cartas[i] = cartas[j]; cartas[j] = tmp;
    }

    while (pares < 8) {
        desenhar_memoria(cartas, aberta, cur);
        b = esperar_botao();
        if (b & BB) return;
        if ((b & ESQ) && cur % 4 > 0) cur--;
        if ((b & DIR) && cur % 4 < 3) cur++;
        if ((b & CIMA) && cur > 3) cur -= 4;
        if ((b & BAIXO) && cur < 12) cur += 4;
        if (!(b & BA) || aberta[cur]) continue;

        aberta[cur] = 1;
        if (primeira < 0) {
            primeira = cur;
        } else {
            if (cartas[cur] == cartas[primeira]) {
                pares++;
            } else {
                desenhar_memoria(cartas, aberta, cur);
                pausa(900);
                aberta[cur] = aberta[primeira] = 0;
            }
            primeira = -1;
        }
    }
    desenhar_memoria(cartas, aberta, -1);
    fim("Achou todos os pares!", 15);
}

/* ---------- 5: cobrinha ---------- */
#define LARG 15
#define ALT 10
static void jogo_cobrinha(void)
{
    int cx[LARG * ALT], cy[LARG * ALT];
    int tam = 3, dx = 1, dy = 0, mx = 1, my = 0, fx = 10, fy = 5;
    int i, x, y, b, nx, ny, comeu;
    uint64_t t = mftb();

    for (i = 0; i < tam; i++) { cx[i] = 4 - i; cy[i] = 5; }

    while (tam < 18) {
        b = ler();
        if (b & BB) return;
        /* nao deixa a cobra voltar para tras */
        if ((b & CIMA) && my != 1) { dx = 0; dy = -1; }
        if ((b & BAIXO) && my != -1) { dx = 0; dy = 1; }
        if ((b & ESQ) && mx != 1) { dx = -1; dy = 0; }
        if ((b & DIR) && mx != -1) { dx = 1; dy = 0; }
        if (tb_diff_msec(mftb(), t) < 280) continue;
        t = mftb();

        mx = dx; my = dy;
        nx = cx[0] + dx; ny = cy[0] + dy;
        comeu = (nx == fx && ny == fy);
        if (nx < 0 || nx >= LARG || ny < 0 || ny >= ALT) break;
        for (i = 0; i < tam - !comeu; i++)
            if (cx[i] == nx && cy[i] == ny) break;
        if (i < tam - !comeu) break;

        if (comeu) tam++;
        for (i = tam - 1; i > 0; i--) { cx[i] = cx[i - 1]; cy[i] = cy[i - 1]; }
        cx[0] = nx; cy[0] = ny;
        if (comeu) {
            do {
                fx = rand() % LARG; fy = rand() % ALT;
                for (i = 0; i < tam; i++)
                    if (cx[i] == fx && cy[i] == fy) break;
            } while (i < tam);
        }

        console_clrscr();
        printf("\n  COBRINHA   Frutas: %d/15\n\n  +------------------------------+\n", tam - 3);
        for (y = 0; y < ALT; y++) {
            printf("  |");
            for (x = 0; x < LARG; x++) {
                for (i = 0; i < tam; i++)
                    if (cx[i] == x && cy[i] == y) break;
                if (i == 0) printf("@@");
                else if (i < tam) printf("oo");
                else if (x == fx && y == fy) printf("<>");
                else printf("  ");
            }
            printf("|\n");
        }
        printf("  +------------------------------+\n  Direcional = virar   B = sair\n");
    }
    fim(tam >= 18 ? "Voce venceu!" : "Fim de jogo!", tam - 3);
}

/* ---------- 6: genius (repita a sequencia) ---------- */
static void jogo_genius(void)
{
    static const int botao[4] = { CIMA, BAIXO, ESQ, DIR };
    static const char *nome[4] = { "CIMA", "BAIXO", "ESQUERDA", "DIREITA" };
    int seq[8], n, i, b;

    for (n = 0; n < 8; n++) {
        seq[n] = rand() % 4;
        console_clrscr();
        printf("\n  GENIUS   Memorize!\n");
        pausa(1000);
        for (i = 0; i <= n; i++) {
            console_clrscr();
            printf("\n\n        %s\n", nome[seq[i]]);
            pausa(650);
            console_clrscr();
            pausa(250);
        }
        printf("\n  Sua vez! %d comandos (B = sair)\n", n + 1);
        for (i = 0; i <= n; i++) {
            do b = esperar_botao(); while (!(b & (CIMA | BAIXO | ESQ | DIR | BB)));
            if (b & BB) return;
            if (!(b & botao[seq[i]])) { fim("Errou!", n); return; }
            printf("  ok %d\n", i + 1);
        }
        pausa(500);
    }
    fim("Memoria perfeita!", 15);
}

/* ---------- 7: adivinhe o numero ---------- */
static void jogo_numero(void)
{
    int segredo = rand() % 50 + 1, palpite = 25, tentativas = 6, b;
    const char *dica = "Pensei em um numero de 1 a 50.";

    while (tentativas > 0) {
        console_clrscr();
        printf("\n  ADIVINHE O NUMERO\n\n  %s\n\n", dica);
        printf("  Palpite: %d     Tentativas: %d\n\n", palpite, tentativas);
        printf("  Cima/Baixo = 1   Esq/Dir = 10\n  A = confirmar    B = sair\n");
        b = esperar_botao();
        if (b & BB) return;
        if (b & CIMA) palpite++;
        if (b & BAIXO) palpite--;
        if (b & DIR) palpite += 10;
        if (b & ESQ) palpite -= 10;
        if (palpite < 1) palpite = 1;
        if (palpite > 50) palpite = 50;
        if (b & BA) {
            if (palpite == segredo) { fim("Acertou!", 10); return; }
            dica = palpite < segredo ? "E MAIOR!" : "E MENOR!";
            tentativas--;
        }
    }
    printf("\n  O numero era %d.", segredo);
    fim("Nao foi dessa vez!", 1);
}

/* ---------- menu ---------- */
static void menu_jogos(void)
{
    static const char *nome[7] = { "Pegue as frutas", "Corrida de carro",
        "Jogo da velha", "Jogo da memoria", "Cobrinha", "Genius",
        "Adivinhe o numero" };
    static void (*const jogo[7])(void) = { minijogo, jogo_carro, jogo_velha,
        jogo_memoria, jogo_cobrinha, jogo_genius, jogo_numero };
    static int sel = 0;
    int i, b;

    for (;;) {
        console_clrscr();
        printf("\n  === MINIGAMES ===\n\n");
        for (i = 0; i < 7; i++)
            printf("  %s %s\n", i == sel ? ">" : " ", nome[i]);
        printf("\n  Cima/Baixo = escolher  A = jogar  B = voltar\n");
        b = esperar_botao();
        if (b & BB) return;
        if (b & CIMA) sel = (sel + 6) % 7;
        if (b & BAIXO) sel = (sel + 1) % 7;
        if (b & BA) {
            srand((unsigned)mftb());
            jogo[sel]();
        }
    }
}

int main(void)
{
    uint64_t ultimo;
    int b;

    xenos_init(VIDEO_MODE_AUTO);
    console_init();
    xenon_make_it_faster(XENON_SPEED_FULL);
    usb_init();
    usb_do_poll();

    ultimo = mftb();
    desenhar("Oi! Cuide de mim.");

    while (1) {
        b = ler();

        if (b & BA) {
            if (moedas >= 5) {
                moedas -= 5;
                fome = limitar(fome + 20);
                desenhar("Nham nham!");
            } else {
                desenhar("Sem moedas. Brinque comigo!");
            }
        }
        if (b & BX) {
            if (energia >= 10) {
                alegria = limitar(alegria + 15);
                energia = limitar(energia - 10);
                moedas += 3;
                desenhar("Que divertido!");
            } else {
                desenhar("Estou muito cansado...");
            }
        }
        if (b & BY) {
            energia = limitar(energia + 30);
            desenhar("Zzz...");
        }
        if (b & BB) {
            menu_jogos();
            ultimo = mftb();
            desenhar("Que bom brincar!");
        }

        /* a cada 5 segundos os status caem */
        if (tb_diff_msec(mftb(), ultimo) >= 5000) {
            ultimo = mftb();
            fome = limitar(fome - 3);
            alegria = limitar(alegria - 2);
            energia = limitar(energia - 1);
            desenhar("O tempo passou...");
        }
    }
    return 0;
}
