// client updater server, see updater.h. Formats (client CNewSkin\Update.cpp, packdll):
//   site/info/pid               the client's product id (patcher\server\pid.ini, pid=): the patcher
//                               first checks it and does not update a client whose id differs
//   site/element/version        "<version> 0"
//   site/element/v-<k>.inc      update list for a client k versions behind:
//                                 "# <from> <to>" then "+<md5> /<name>" per file, signed
//   site/element/files.md5      every published file (the patcher's full check), signed
//   site/element/element/<name> a file: its size (4 bytes, little endian) + zlib level 1
//                               (or the bytes as they are when that is not smaller)
// <md5> is the md5 of that stored form. <name> is the path inside element\, each folder
// and the file name in base64 of its UTF-8 (alphabet A-Za-z0-9 + -).
// Signature: RSA PKCS#1 v1.5 over SHA-1 of every line before the signature block,
// then "-----BEGIN ELEMENT SIGNATURE-----" and the signature in base64.
#include "updater.h"
#include "common.h"
#include "props.h"
#include "services.h"

#include <map>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <ws2tcpip.h>
#include <zlib.h>

namespace {

std::mutex g_m;  // publish and the HTTP server's reads of site\ (a publish rewrites it)
std::atomic<bool> g_quit{ false };
SOCKET g_listen = INVALID_SOCKET;

std::string dir() { return g_mgr.base + "\\atualizador"; }
std::string site() { return dir() + "\\site"; }
int base_version() { return std::max(1, g_props.geti("update-base-version")); }

// ------------------------------------------------------------------ the formats

std::string b64_name(const std::string &s)  // the patcher's base64: '-' where the usual one has '/'
{
	static const char *A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-";
	std::string o;
	size_t i = 0;
	for (; i + 2 < s.size(); i += 3) {
		unsigned v = (unsigned char)s[i] << 16 | (unsigned char)s[i + 1] << 8 | (unsigned char)s[i + 2];
		o += A[v >> 18 & 63]; o += A[v >> 12 & 63]; o += A[v >> 6 & 63]; o += A[v & 63];
	}
	if (i + 1 == s.size()) {
		unsigned v = (unsigned char)s[i] << 16;
		o += A[v >> 18 & 63]; o += A[v >> 12 & 63]; o += "==";
	} else if (i + 2 == s.size()) {
		unsigned v = (unsigned char)s[i] << 16 | (unsigned char)s[i + 1] << 8;
		o += A[v >> 18 & 63]; o += A[v >> 12 & 63]; o += A[v >> 6 & 63]; o += '=';
	}
	return o;
}

// "surfaces/minimaps/a.dds" -> "/c3VyZmFjZXM=/bWluaW1hcHM=/YS5kZHM="
std::string encoded_path(const std::string &rel)
{
	std::string o;
	for (const std::string &part : split(rel, '/')) o += "/" + b64_name(part);
	return o;
}

// what the patcher keeps of a file (packdll CalcCompressFile)
std::string stored_form(const std::string &data)
{
	std::string out(4, '\0');
	for (int i = 0; i < 4; ++i) out[i] = (char)((data.size() >> (8 * i)) & 255);
	uLongf n = compressBound(data.size());
	std::string z(n, '\0');
	if (compress2((Bytef *)&z[0], &n, (const Bytef *)data.data(), data.size(), 1) == Z_OK && n < data.size())
		out += z.substr(0, n);
	else
		out += data;
	return out;
}

std::string md5_hex(const std::string &d)
{
	std::string r = md5_raw(d);
	return hex((const unsigned char *)r.data(), r.size());
}

// the signed text: the lines, then the signature block
bool sign(const std::string &text, std::string &signed_text, std::string &err)
{
	std::string pem;
	if (!read_file(dir() + "\\chave-privada.pem", pem)) {
		err = T("falta a chave atualizador\\chave-privada.pem");
		return false;
	}
	BIO *b = BIO_new_mem_buf(pem.data(), (int)pem.size());
	EVP_PKEY *key = PEM_read_bio_PrivateKey(b, nullptr, nullptr, nullptr);
	BIO_free(b);
	if (!key) {
		err = T("a chave atualizador\\chave-privada.pem nao e uma chave RSA valida");
		return false;
	}
	EVP_MD_CTX *ctx = EVP_MD_CTX_new();
	size_t len = 0;
	std::string sig;
	bool ok = EVP_DigestSignInit(ctx, nullptr, EVP_sha1(), nullptr, key) == 1 &&
	          EVP_DigestSignUpdate(ctx, text.data(), text.size()) == 1 && EVP_DigestSignFinal(ctx, nullptr, &len) == 1;
	if (ok) {
		sig.resize(len);
		ok = EVP_DigestSignFinal(ctx, (unsigned char *)&sig[0], &len) == 1;
		sig.resize(len);
	}
	EVP_MD_CTX_free(ctx);
	EVP_PKEY_free(key);
	if (!ok || sig.size() > 256) {
		err = T("nao foi possivel assinar (chave maior que 2048 bits?)");
		return false;
	}
	std::string b64(4 * ((sig.size() + 2) / 3) + 1, '\0');
	b64.resize(EVP_EncodeBlock((unsigned char *)&b64[0], (const unsigned char *)sig.data(), (int)sig.size()));
	signed_text = text + "-----BEGIN ELEMENT SIGNATURE-----\n";
	for (size_t i = 0; i < b64.size(); i += 64) signed_text += b64.substr(i, 64) + "\n";
	return true;
}

// ------------------------------------------------------------------ the key and the client's files

// the address players reach this PC at: update-address, or this PC's IPv4 on the local network
std::string public_address()
{
	std::string a = trim(g_props.get("update-address"));
	if (!a.empty()) return a;
	char host[256] = "";
	addrinfo hints{}, *res = nullptr;
	hints.ai_family = AF_INET;
	std::string best = "127.0.0.1";
	int best_rank = 0;
	if (gethostname(host, sizeof(host)) == 0 && getaddrinfo(host, nullptr, &hints, &res) == 0) {
		for (addrinfo *p = res; p; p = p->ai_next) {
			const unsigned char *b = (const unsigned char *)&((sockaddr_in *)p->ai_addr)->sin_addr;
			int rank = b[0] == 127 || (b[0] == 169 && b[1] == 254) ? 0
			         : b[0] == 192 && b[1] == 168 ? 3
			         : b[0] == 10 || (b[0] == 172 && b[1] >= 16 && b[1] <= 31) ? 2 : 1;
			if (rank > best_rank) {
				char s[32];
				snprintf(s, sizeof(s), "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
				best = s;
				best_rank = rank;
			}
		}
		freeaddrinfo(res);
	}
	return best;
}

// chave-privada.pem (created on the first start) and chave-publica.pem (from the private one)
bool ensure_keys(std::string &err)
{
	std::string priv = dir() + "\\chave-privada.pem", pub = dir() + "\\chave-publica.pem";
	EVP_PKEY *key = nullptr;
	std::string pem;
	if (read_file(priv, pem)) {
		BIO *b = BIO_new_mem_buf(pem.data(), (int)pem.size());
		key = PEM_read_bio_PrivateKey(b, nullptr, nullptr, nullptr);
		BIO_free(b);
		if (!key) { err = T("a chave atualizador\\chave-privada.pem nao e uma chave RSA valida"); return false; }
	} else {
		key = EVP_RSA_gen(2048);
		BIO *b = BIO_new(BIO_s_mem());
		if (!key || !PEM_write_bio_PrivateKey(b, key, nullptr, nullptr, 0, nullptr, nullptr)) {
			BIO_free(b); EVP_PKEY_free(key);
			err = T("nao foi possivel criar a chave do atualizador");
			return false;
		}
		char *d; long n = BIO_get_mem_data(b, &d);
		bool ok = write_file(priv, std::string(d, n));
		BIO_free(b);
		if (!ok) { EVP_PKEY_free(key); err = T("nao foi possivel gravar ") + priv; return false; }
		logf("atualizacao", C_WHITE, "chave nova criada: atualizador\\chave-privada.pem - guarde uma copia e nunca a distribua");
	}
	BIO *b = BIO_new(BIO_s_mem());
	bool ok = PEM_write_bio_PUBKEY(b, key) == 1;
	char *d; long n = BIO_get_mem_data(b, &d);
	std::string public_pem(d, ok ? n : 0), old;
	BIO_free(b);
	EVP_PKEY_free(key);
	if (!ok) { err = T("nao foi possivel ler a chave publica"); return false; }
	if (!(read_file(pub, old) && old == public_pem) && !write_file(pub, public_pem)) {
		err = T("nao foi possivel gravar ") + pub;
		return false;
	}
	return true;
}

std::string utf16le(const std::string &utf8)
{
	int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), nullptr, 0);
	std::wstring w(n, L'\0');
	if (n) MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), &w[0], n);
	return std::string("\xFF\xFE") + std::string((const char *)w.data(), w.size() * 2);
}

// atualizador\client\: what goes over the game folder so its patcher finds and trusts this server
std::string write_client_files(std::string &err)
{
	std::string out = dir() + "\\client", srv = out + "\\patcher\\server";
	std::string name = g_props.get("server-name"), pub;
	name.erase(std::remove(name.begin(), name.end(), '"'), name.end());
	if (trim(name).empty()) name = T("Servidor");
	std::string url = "http://" + public_address() + ":" + std::to_string(g_props.geti("update-port")) + "/";
	make_dirs(srv);
	if (!read_file(dir() + "\\chave-publica.pem", pub) || !write_file(srv + "\\chave-publica.pem", pub) ||
	    !write_file(srv + "\\updateserver.txt", utf16le("\"" + name + "\"\t\t\"" + url + "\"\r\n")) ||
	    !write_file(out + "\\" + T("COMO-USAR.txt"),
	        T("Copie a pasta patcher daqui para dentro da pasta do jogo (a que tem element\\ e patcher\\),\r\n"
	        "substituindo os arquivos. Depois abra o jogo pelo patcher\\patcher.exe.\r\n\r\n"
	        "  patcher\\server\\updateserver.txt   o endereco deste servidor: ") + url + T("\r\n"
	        "  patcher\\server\\chave-publica.pem  a chave que confirma que as atualizacoes vem deste servidor\r\n\r\n"
	        "O endereco e o do PC do servidor na rede local. Para jogadores pela internet, ponha o IP\r\n"
	        "publico em update-address no server.properties e reinicie o pwserver: esta pasta e\r\n"
	        "recriada a cada inicio.\r\n"))) {
		err = T("nao foi possivel gravar ") + out;
		return "";
	}
	return url;
}

// ------------------------------------------------------------------ the published state

struct Entry { int version; std::string path, md5; };

std::vector<Entry> load_history()
{
	std::vector<Entry> h;
	std::string t;
	if (!read_file(dir() + "\\versoes.txt", t)) return h;
	for (const std::string &line : split(t, '\n')) {
		std::string l = trim(line);
		if (l.empty() || l[0] == '#') continue;
		size_t a = l.find(' '), b = l.rfind(' ');
		if (a == std::string::npos || a == b) continue;
		h.push_back({ atoi(l.c_str()), l.substr(a + 1, b - a - 1), l.substr(b + 1) });
	}
	return h;
}

int current_version(const std::vector<Entry> &h)
{
	int v = base_version();
	for (const Entry &e : h) v = std::max(v, e.version);
	return v;
}

// the newest md5 of each path changed after version 'from'
std::map<std::string, std::string> changes_since(const std::vector<Entry> &h, int from)
{
	std::map<std::string, std::string> m;
	for (const Entry &e : h)
		if (e.version > from) m[e.path] = e.md5;
	return m;
}

std::string list_lines(const std::map<std::string, std::string> &files)
{
	std::string t;
	for (const auto &f : files) t += "+" + f.second + " " + encoded_path(f.first) + "\n";
	return t;
}

// version, every v-<k>.inc and files.md5 from versoes.txt
bool write_site(const std::vector<Entry> &h, std::string &err)
{
	int now = current_version(h), base = base_version();
	make_dirs(site() + "\\info");
	if (!write_file(site() + "\\info\\pid", std::to_string(std::max(1, g_props.geti("update-pid"))))) {
		err = T("nao foi possivel gravar ") + site() + "\\info";
		return false;
	}
	std::string el = site() + "\\element";
	make_dirs(el + "\\element");
	std::string text;
	// a client k versions behind; a client older than the base version (or whose packages
	// hold an older version) gets everything published since the base
	for (int k = 1; k <= now; ++k) {
		int from = now - k;
		std::string head = "# " + std::to_string(from < base ? 0 : from) + " " + std::to_string(now) + "\n";
		if (!sign(head + list_lines(changes_since(h, from < base ? 0 : from)), text, err) ||
		    !write_file(el + "\\v-" + std::to_string(k) + ".inc", text)) {
			if (err.empty()) err = T("nao foi possivel gravar ") + el;
			return false;
		}
	}
	if (!sign("# " + std::to_string(now) + "\n" + list_lines(changes_since(h, 0)), text, err) ||
	    !write_file(el + "\\files.md5", text) || !write_file(el + "\\version", std::to_string(now) + " 0\n")) {
		if (err.empty()) err = T("nao foi possivel gravar ") + el;
		return false;
	}
	return true;
}

// files under novos\, as "a/b/c.ext" (relative, forward slashes)
void walk(const std::string &root, const std::string &rel, std::vector<std::string> &out)
{
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(widen(root + (rel.empty() ? "" : "\\" + rel) + "\\*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		std::string n = narrow(fd.cFileName);
		if (n == "." || n == "..") continue;
		std::string r = rel.empty() ? n : rel + "/" + n;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) walk(root, r, out);
		else out.push_back(r);
	} while (FindNextFileW(h, &fd));
	FindClose(h);
}

std::string win(std::string p)
{
	for (char &c : p) if (c == '/') c = '\\';
	return p;
}

void publish()
{
	std::lock_guard<std::mutex> l(g_m);
	std::string novos = dir() + "\\novos";
	make_dirs(novos);
	std::vector<std::string> files;
	walk(novos, "", files);
	if (files.empty()) {
		INFO("atualizacao: a pasta atualizador\\novos esta vazia. Coloque nela os arquivos novos do client, "
		     "na mesma estrutura da pasta element (ex: novos\\ElementClient2.exe, novos\\surfaces\\minimaps\\...)");
		return;
	}
	std::vector<Entry> h = load_history();
	std::map<std::string, std::string> latest = changes_since(h, 0);
	int next = current_version(h) + 1;
	std::vector<Entry> added;
	std::vector<std::string> same;
	for (const std::string &rel : files) {
		std::string data;
		if (!read_file(novos + "\\" + win(rel), data)) {
			ERR("atualizacao: nao foi possivel ler novos\\%s", win(rel).c_str());
			return;
		}
		std::string key = lower(rel);  // Windows and the packages ignore case: one name per file
		std::string form = stored_form(data), md5 = md5_hex(form);
		auto it = latest.find(key);
		if (it != latest.end() && it->second == md5) {
			same.push_back(rel);
			continue;
		}
		std::string dest = site() + "\\element\\element" + win(encoded_path(key));
		make_dirs(dest.substr(0, dest.rfind('\\')));
		if (!write_file(dest, form)) {
			ERR("atualizacao: nao foi possivel gravar %s", dest.c_str());
			return;
		}
		added.push_back({ next, key, md5 });
	}
	if (added.empty()) {
		INFO("atualizacao: nada mudou - os %d arquivo(s) de novos\\ ja estao publicados iguais", (int)same.size());
		return;
	}
	std::vector<Entry> all = h;
	all.insert(all.end(), added.begin(), added.end());
	std::string err;
	if (!write_site(all, err)) {
		ERR("atualizacao: %s - nada foi publicado", err.c_str());
		write_site(h, err);  // back to what was there
		return;
	}
	std::string hist;
	read_file(dir() + "\\versoes.txt", hist);
	if (hist.empty()) hist = "# <versao> <arquivo dentro de element> <md5> - escrito pelo pwserver, nao edite\n";
	for (const Entry &e : added) hist += std::to_string(e.version) + " " + e.path + " " + e.md5 + "\n";
	write_file(dir() + "\\versoes.txt", hist);
	// out of novos\ so the next publish only has what is new
	std::string keep = dir() + "\\publicados\\" + std::to_string(next);
	for (const std::string &rel : files) {
		std::string to = keep + "\\" + win(rel);
		make_dirs(to.substr(0, to.rfind('\\')));
		MoveFileExW(widen(novos + "\\" + win(rel)).c_str(), widen(to).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED);
	}
	remove_tree(novos);
	make_dirs(novos);
	logf("atualizacao", C_GREEN, "versao %d publicada: %d arquivo(s) novo(s)%s", next, (int)added.size(),
	     same.empty() ? "" : (" (" + std::to_string(same.size()) + T(" iguais ao publicado, ignorados)")).c_str());
	for (const Entry &e : added) logf("atualizacao", C_WHITE, "  %s", e.path.c_str());
	INFO("atualizacao: os jogadores recebem ao abrir o patcher (patcher\\patcher.exe)");
}

// ------------------------------------------------------------------ HTTP

bool send_all(SOCKET s, const char *d, size_t n)
{
	while (n) {
		int k = send(s, d, (int)std::min<size_t>(n, 65536), 0);
		if (k <= 0) return false;
		d += k;
		n -= k;
	}
	return true;
}

void reply(SOCKET s, const char *status, const std::string &extra = "", size_t len = 0)
{
	std::string h = std::string("HTTP/1.1 ") + status + "\r\nServer: pwserver\r\nCache-Control: no-cache\r\nConnection: close\r\n" +
	                extra + "Content-Length: " + std::to_string(len) + "\r\n\r\n";
	send_all(s, h.data(), h.size());
}

void serve(SOCKET s, std::string from)
{
	DWORD t = 15000;
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&t, sizeof(t));
	std::string req;
	char buf[2048];
	while (req.find("\r\n\r\n") == std::string::npos && req.size() < 8192) {
		int n = recv(s, buf, sizeof(buf), 0);
		if (n <= 0) break;
		req.append(buf, n);
	}
	std::vector<std::string> first = split_ws(req.substr(0, req.find("\r\n")));
	if (first.size() < 2 || (first[0] != "GET" && first[0] != "HEAD")) {
		reply(s, "405 Method Not Allowed");
		closesocket(s);
		return;
	}
	// the URL path below site\: no "..", the patcher's "./" parts dropped
	std::string url = first[1].substr(0, first[1].find('?')), path;
	bool bad = false;
	for (const std::string &part : split(url, '/')) {
		if (part.empty() || part == ".") continue;
		if (part == ".." || part.find('\\') != std::string::npos || part.find(':') != std::string::npos) bad = true;
		path += "\\" + part;
	}
	std::string data;
	bool found = false;
	if (!bad && !path.empty()) {
		std::lock_guard<std::mutex> l(g_m);
		found = file_exists(site() + path) && read_file(site() + path, data);
	}
	if (!found) {
		reply(s, "404 Not Found");
		closesocket(s);
		return;
	}
	// resume: "Range: bytes=N-" (the patcher writes "RANGE: bytes= N -")
	size_t start = 0;
	std::string low = lower(req);
	size_t r = low.find("\r\nrange:");
	if (r != std::string::npos) {
		size_t eq = low.find('=', r);
		if (eq != std::string::npos && eq < low.find("\r\n", r + 2)) start = strtoul(low.c_str() + eq + 1, nullptr, 10);
	}
	bool head = first[0] == "HEAD";
	if (start > 0 && start < data.size()) {
		reply(s, "206 Partial Content",
		      "Content-Range: bytes " + std::to_string(start) + "-" + std::to_string(data.size() - 1) + "/" +
		          std::to_string(data.size()) + "\r\n",
		      data.size() - start);
		if (!head) send_all(s, data.data() + start, data.size() - start);
	} else {
		reply(s, "200 OK", "Content-Type: application/octet-stream\r\n", data.size());
		if (!head) send_all(s, data.data(), data.size());
	}
	shutdown(s, SD_SEND);
	closesocket(s);
	(void)from;
}

void accept_loop(SOCKET ls)
{
	for (;;) {
		sockaddr_in a{};
		int len = sizeof(a);
		SOCKET c = accept(ls, (sockaddr *)&a, &len);
		if (c == INVALID_SOCKET) break;
		char ip[INET_ADDRSTRLEN] = "";
		inet_ntop(AF_INET, &a.sin_addr, ip, sizeof(ip));
		std::thread(serve, c, std::string(ip)).detach();
	}
}

}  // namespace

void updater_start()
{
	if (!g_props.getb("update-server")) return;
	make_dirs(dir() + "\\novos");
	std::string err, url;
	if (!ensure_keys(err)) {
		WARN("atualizacao: %s - sem ela o patcher recusa as atualizacoes", err.c_str());
	} else {
		std::lock_guard<std::mutex> l(g_m);
		if (!write_site(load_history(), err)) WARN("atualizacao: %s", err.c_str());
		url = write_client_files(err);
		if (url.empty()) WARN("atualizacao: %s", err.c_str());
	}
	int port = g_props.geti("update-port");
	SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	sockaddr_in a{};
	a.sin_family = AF_INET;
	a.sin_port = htons((u_short)port);
	a.sin_addr.s_addr = INADDR_ANY;
	if (ls == INVALID_SOCKET || bind(ls, (sockaddr *)&a, sizeof(a)) != 0 || listen(ls, SOMAXCONN) != 0) {
		WARN("atualizacao: nao foi possivel usar a porta %d (outro programa usando?) - o patcher nao vai encontrar atualizacoes", port);
		if (ls != INVALID_SOCKET) closesocket(ls);
		return;
	}
	g_quit = false;
	g_listen = ls;
	std::thread(accept_loop, ls).detach();
	logf("atualizacao", C_WHITE, "servidor de atualizacao do client na porta %d, versao %d (comando: atualizacao)",
	     port, current_version(load_history()));
	if (!url.empty())
		INFO("atualizacao: arquivos para o client em atualizador\\client (endereco %s) - veja o COMO-USAR.txt de la", url.c_str());
}

void updater_stop()
{
	g_quit = true;
	if (g_listen != INVALID_SOCKET) {
		closesocket(g_listen);
		g_listen = INVALID_SOCKET;
	}
}

void updater_command(const std::string &arg)
{
	if (!g_props.getb("update-server")) { INFO("atualizador desligado (update-server=false no server.properties)"); return; }
	if (arg == "publicar" || arg == "publish") { publish(); return; }
	if (!arg.empty()) { ERR("uso: atualizacao [publicar]"); return; }
	std::vector<Entry> h = load_history();
	std::vector<std::string> novos;
	walk(dir() + "\\novos", "", novos);
	INFO("atualizacao: versao %d (base %d), %d arquivo(s) publicados, %d em atualizador\\novos esperando o 'atualizacao publicar'",
	     current_version(h), base_version(), (int)changes_since(h, 0).size(), (int)novos.size());
	INFO("para o client: copie atualizador\\client\\patcher por cima da pasta patcher do jogo (endereco http://%s:%d/)",
	     public_address().c_str(), g_props.geti("update-port"));
}
