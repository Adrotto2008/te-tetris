#ifdef __linux__

#include "utilita_linux.hpp"

using namespace std;
using namespace chrono;

using json = nlohmann::json;
using ordered_json = nlohmann::ordered_json;

int timer_input;
int timer_input_origine = 1000;
int timer_caduta;
int timer_caduta_origine = 300;
int timer_scambio = 15000;
ordered_json config;
termios term_originale{};
static bool term_salvato = false;
static bool cleanup_registrato = false;

static void ripristina_terminale_atexit() {
    if (term_salvato) {
        tcsetattr(STDIN_FILENO, TCSANOW, &term_originale);
    }
    const char* seq = "\033[?25h\033[0m";
    (void)!write(STDOUT_FILENO, seq, 10);
}

static void gestisci_segnale(int sig) {
    ripristina_terminale_atexit();
    _exit(128 + sig);
}


// ---------------- DTO ----------------

json casellaToJson(const CasellaDTO& c) {
    return json{{"id", c.id}, {"colore", string(1, c.colore)}, {"blocco", string(1, c.blocco)}};
}

CasellaDTO casellaFromJson(const json& j) {
    CasellaDTO c;
    c.id = j.at("id").get<int>();
    c.colore = j.at("colore").get<string>()[0];
    c.blocco = j.at("blocco").get<string>()[0];
    return c;
}

json messageToJson(const MessageDTO& m) {
    json grid = json::array();
    for (int r = 0; r < GRID_ROWS; r++) {
        json row = json::array();
        for (int c = 0; c < GRID_COLS; c++)
            row.push_back(casellaToJson(m.caselle[r][c]));
        grid.push_back(row);
    }
    return {
        {"from", string(m.from)},
        {"caselle", grid},
        {"seed", m.seed},
        {"GameOver", m.GameOver},
        {"score", m.score},
        {"to", string(m.to)}
    };
}

MessageDTO messageFromJson(const json& j) {
    MessageDTO m{};
    strncpy(m.from, j.at("from").get<string>().c_str(), MAX_STR_LEN - 1);
    strncpy(m.to, j.at("to").get<string>().c_str(), MAX_STR_LEN - 1);
    m.seed = j.at("seed").get<int>();
    m.GameOver = j.at("GameOver").get<bool>();
    m.score = j.at("score").get<int>();

    auto grid = j.at("caselle");
    for (int r = 0; r < GRID_ROWS; r++)
        for (int c = 0; c < GRID_COLS; c++)
            m.caselle[r][c] = casellaFromJson(grid[r][c]);

    return m;
}

RoomDTO roomFromJson(const json& j) {
    RoomDTO r{};
    r.id = j.at("id").get<int>();

    auto mems = j.at("members");
    r.memberCount = min((int)mems.size(), MAX_PLAYERS);

    for (int i = 0; i < r.memberCount; i++) {
        if (!mems[i].is_null())
            strncpy(r.members[i], mems[i].get<string>().c_str(), MAX_STR_LEN - 1);
    }

    return r;
}

GameStartedDTO gameStartedFromJson(const json& j) {
    GameStartedDTO g{};
    g.roomId = j.at("roomId").get<int>();
    auto pls = j.at("players");
    g.playerCount = min((int)pls.size(), MAX_PLAYERS);
    for (int i = 0; i < g.playerCount; i++)
        strncpy(g.players[i], pls[i].get<string>().c_str(), MAX_STR_LEN - 1);
    return g;
}

// ---- Conversioni automatiche JSON ----

void to_json(json& j, const MessageDTO& m) { j = messageToJson(m); }
void from_json(const json& j, MessageDTO& m) { m = messageFromJson(j); }

void to_json(json& j, const RoomDTO& r) {
    j = {{"id", r.id}, {"owner", string(r.owner)}, {"name", string(r.name)}, {"members", json::array()}};
    for(int i = 0; i < r.memberCount; i++)
        j["members"].push_back(string(r.members[i]));
}

void from_json(const json& j, RoomDTO& r) {
    r.id = j.at("id").get<int>();
    strncpy(r.owner, j.at("owner").get<string>().c_str(), MAX_STR_LEN-1);
    strncpy(r.name, j.at("name").get<string>().c_str(), MAX_STR_LEN-1);
    auto mems = j.at("members");
    r.memberCount = min((int)mems.size(), MAX_PLAYERS);
    for(int i = 0; i < r.memberCount; i++)
        strncpy(r.members[i], mems[i].get<string>().c_str(), MAX_STR_LEN-1);
}

void to_json(json& j, const GameStartedDTO& g) {
    j = {{"roomId", g.roomId}, {"players", json::array()}};
    for(int i = 0; i < g.playerCount; i++)
        j["players"].push_back(string(g.players[i]));
}

void from_json(const json& j, GameStartedDTO& g) {
    g.roomId = j.at("roomId").get<int>();
    auto pls = j.at("players");
    g.playerCount = min((int)pls.size(), MAX_PLAYERS);
    for(int i = 0; i < g.playerCount; i++)
        strncpy(g.players[i], pls[i].get<string>().c_str(), MAX_STR_LEN-1);
}

// ---------------- Config ----------------

string apri_config() {
    ifstream file("config.json");
    if (!file) return inizializza_config();
    
    stringstream ss;
    ss << file.rdbuf();
    config = ordered_json::parse(ss.str());

    // assegna valori agli array
    carica_due_tasti(config, "rotazione", ROTAZIONE[0], ROTAZIONE[1]);
    carica_due_tasti(config, "rotazione_doppia", ROTAZIONE_DOPPIA[0], ROTAZIONE_DOPPIA[1]);
    carica_due_tasti(config, "rotazione_antioraria", ROTAZIONE_ANTIORARIA[0], ROTAZIONE_ANTIORARIA[1]);
    carica_due_tasti(config, "sinistra", SINISTRA[0], SINISTRA[1]);
    carica_due_tasti(config, "destra", DESTRA[0], DESTRA[1]);
    carica_due_tasti(config, "caduta_veloce", CADUTA_VELOCE[0], CADUTA_VELOCE[1]);
    carica_due_tasti(config, "caduta_istantanea", CADUTA_ISTANTANEA[0], CADUTA_ISTANTANEA[1]);
    carica_due_tasti(config, "cambio", CAMBIO[0], CAMBIO[1]);

    BLOCCO_SINISTRA = config.at("blocco_sinistra").get<string>();
    BLOCCO_DESTRA = config.at("blocco_destra").get<string>();
    BLOCCO_GHOST_SINISTRA = config.at("ghost_block_sinistra").get<string>();
    BLOCCO_GHOST_DESTRA = config.at("ghost_block_destra").get<string>();

    AUDIO_MUSICA = config.at("musica").get<float>();
    AUDIO_SUONI  = config.at("suoni").get<float>();

    std::string nome = config["nome"];
    file.close();
    disabilita_echo();
    setlocale(LC_ALL, "");
    return nome;
}

string inizializza_config() {
    string nome;

    ripristina_echo();
    mostra_cursore();
    scritta(10, "hey player, come ti chiami?");
    ripristina_echo();
    getline(cin, nome);
    nascondi_cursore();
    
    if(nome == "")
        nome = "player";

    salva_config(nome);

    disabilita_echo();
    setlocale(LC_ALL, "");

    return nome;
}

void salva_config(std::string nome) {

    if (config.is_null())
        config = ordered_json::object();
    
    if(nome != "")
        config["nome"] = nome;

    scrivi_due_tasti(config, "rotazione", ROTAZIONE[0], ROTAZIONE[1]);
    scrivi_due_tasti(config, "rotazione_doppia", ROTAZIONE_DOPPIA[0], ROTAZIONE_DOPPIA[1]);
    scrivi_due_tasti(config, "rotazione_antioraria", ROTAZIONE_ANTIORARIA[0], ROTAZIONE_ANTIORARIA[1]);
    scrivi_due_tasti(config, "sinistra", SINISTRA[0], SINISTRA[1]);
    scrivi_due_tasti(config, "destra", DESTRA[0], DESTRA[1]);
    scrivi_due_tasti(config, "caduta_veloce", CADUTA_VELOCE[0], CADUTA_VELOCE[1]);
    scrivi_due_tasti(config, "caduta_istantanea", CADUTA_ISTANTANEA[0], CADUTA_ISTANTANEA[1]);
    scrivi_due_tasti(config, "cambio", CAMBIO[0], CAMBIO[1]);
    config["blocco_sinistra"]      = BLOCCO_SINISTRA;
    config["blocco_destra"]        = BLOCCO_DESTRA;
    config["ghost_block_sinistra"] = BLOCCO_GHOST_SINISTRA;
    config["ghost_block_destra"]   = BLOCCO_GHOST_DESTRA;
    config["musica"]        = AUDIO_MUSICA;
    config["suoni"]         = AUDIO_SUONI;
    

    ofstream file("config.json");
    file << config.dump(4);
}

void scrivi_due_tasti(ordered_json& cfg, const char* chiave, const char& a, const char& b){
    cfg[chiave] = { std::string(1, a), std::string(1, b) };
}

void carica_due_tasti(const ordered_json& cfg, const char* chiave, char& a, char& b){
    a = cfg.at(chiave)[0].get<std::string>()[0];
    b = cfg.at(chiave)[1].get<std::string>()[0];
}

// ---------------- Console ----------------

void cmd_type(){
    setvbuf(stdout, nullptr, _IONBF, 0);
}

void disabilita_echo() {
    if (!isatty(STDIN_FILENO)) return;
    if (!term_salvato) {
        if (tcgetattr(STDIN_FILENO, &term_originale) == 0) {
            term_salvato = true;
        }
    }
    if (!cleanup_registrato) {
        atexit(ripristina_terminale_atexit);
        std::signal(SIGINT, gestisci_segnale);
        std::signal(SIGTERM, gestisci_segnale);
        cleanup_registrato = true;
    }
    termios nuovo = term_originale;
    nuovo.c_lflag &= ~(ICANON | ECHO); // disabilita canonica e echo
    nuovo.c_cc[VMIN] = 1;
    nuovo.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &nuovo);
}

void ripristina_echo() {
    if (!isatty(STDIN_FILENO)) return;
    if (term_salvato) {
        tcsetattr(STDIN_FILENO, TCSANOW, &term_originale);
    } else {
        termios t;
        if (tcgetattr(STDIN_FILENO, &t) == 0) {
            t.c_lflag |= (ICANON | ECHO);
            tcsetattr(STDIN_FILENO, TCSANOW, &t);
        }
    }
}

void scritta(int dormi, const std::string& testo) {
    for (char c : testo) {
        cout << c << flush;
        if (dormi > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(dormi));
            if (kbhit()) { _getch(); dormi = 0; }
        }
    }
}

void pulisci() { cout << "\033[2J\033[H" << flush; }
void cursore_manuale(short x, short y) { cout << "\033[" << y+1 << ";" << x+1 << "H" << flush; }
void posizione_cursore(COORD c) { cursore_manuale(c.X, c.Y); }
void cursore_alto(COORD* c, short d) { c->Y -= d; posizione_cursore(*c); }
void cursore_basso(COORD* c, short d) { c->Y += d; posizione_cursore(*c); }
void cursore_sinistra(COORD* c, short d) { c->X -= d; posizione_cursore(*c); }
void cursore_destra(COORD* c, short d) { c->X += d; posizione_cursore(*c); }
COORD posizione_attuale() {
    COORD posizione{0, 0};
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        return posizione;
    }

    termios oldt{};
    if (tcgetattr(STDIN_FILENO, &oldt) != 0) {
        return posizione;
    }
    termios raw = oldt;
    raw.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);

    const char* query = "\033[6n";
    if (write(STDOUT_FILENO, query, 4) == 4) {
        std::string resp;
        char ch = 0;
        for (int i = 0; i < 32; ++i) {
            struct pollfd pfd{STDIN_FILENO, POLLIN, 0};
            if (poll(&pfd, 1, 50) <= 0) break;
            if (read(STDIN_FILENO, &ch, 1) != 1) break;
            resp.push_back(ch);
            if (ch == 'R') break;
        }
        int row = 0, col = 0;
        size_t pos = resp.find("\033[");
        if (pos != std::string::npos && sscanf(resp.c_str() + pos, "\033[%d;%dR", &row, &col) == 2) {
            posizione.Y = static_cast<short>(row - 1);
            posizione.X = static_cast<short>(col - 1);
        }
    }

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    return posizione;
}
void nascondi_cursore() { cout << "\033[?25l" << flush; }
void mostra_cursore()   { cout << "\033[?25h" << flush; }
void cmd_grande() { /* non esiste su Linux → no-op */ }

// ---------------- Input ----------------

int _getch() {
    if (!isatty(STDIN_FILENO)) {
        unsigned char ch = 0;
        return (read(STDIN_FILENO, &ch, 1) == 1) ? static_cast<int>(ch) : EOF;
    }
    termios oldt{};
    tcgetattr(STDIN_FILENO, &oldt);
    termios newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    newt.c_cc[VMIN] = 1;
    newt.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    unsigned char ch = 0;
    ssize_t n = read(STDIN_FILENO, &ch, 1);
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    return (n == 1) ? static_cast<int>(ch) : EOF;
}

bool kbhit() {
    struct pollfd pfd{STDIN_FILENO, POLLIN, 0};
    return poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN);
}

// ---- Utilità ----

int numero_casuale(int min, int max) {
    // Controllo per evitare intervallo non valido
    if (min > max) {
        std::swap(min, max);
    }
    
    // Usa l'orologio di sistema come seed
    static std::random_device rd;
    static std::mt19937 gen(rd());
    
    std::uniform_int_distribution<int> distrib(min, max);
    
    return distrib(gen);
}

#endif