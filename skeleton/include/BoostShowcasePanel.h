#pragma once

// Structured Multi-Tab Boost Showcase Panel for ModuleShowcaseTabs.h.
// Nested wxNotebook inside "Boost / Net":
//   1. TCP/IP Echo Server & Client (Boost.Asio)
//   2. Email Sender (SMTP RFC-5321 Client + Built-in Local Mock SMTP Server)
//   3. HTTP/1.1 Test Server & GET Client (Boost.Asio)
//   4. Numerics, UUID, CRC & BGL Dijkstra Shortest Path (header-only Boost)

#include <atomic>
#include <chrono>
#include <cstring>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <wx/button.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#if defined(_WIN32) && !defined(WIN32_LEAN_AND_MEAN)
#define WIN32_LEAN_AND_MEAN
#endif

#if __has_include(<boost/version.hpp>)
#include <boost/version.hpp>
#define SHOWCASE_BOOST_HDR_OK 1
#endif

#if defined(SHOWCASE_BOOST_HDR_OK) && __has_include(<boost/asio.hpp>)
#include <boost/asio.hpp>
#define SHOWCASE_BOOST_ASIO_OK 1
#endif

#if defined(SHOWCASE_BOOST_HDR_OK) && __has_include(<boost/multiprecision/cpp_int.hpp>) && __has_include(<boost/multiprecision/cpp_dec_float.hpp>)
#include <boost/multiprecision/cpp_dec_float.hpp>
#include <boost/multiprecision/cpp_int.hpp>
#define SHOWCASE_BOOST_MP_OK 1
#endif

#if defined(SHOWCASE_BOOST_HDR_OK) && __has_include(<boost/uuid/uuid.hpp>) && __has_include(<boost/uuid/uuid_generators.hpp>) && __has_include(<boost/uuid/uuid_io.hpp>)
#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>
#define SHOWCASE_BOOST_UUID_OK 1
#endif

#if defined(SHOWCASE_BOOST_HDR_OK) && __has_include(<boost/crc.hpp>)
#include <boost/crc.hpp>
#define SHOWCASE_BOOST_CRC_OK 1
#endif

#if defined(SHOWCASE_BOOST_HDR_OK) && __has_include(<boost/algorithm/string.hpp>)
#include <boost/algorithm/string.hpp>
#define SHOWCASE_BOOST_ALGO_OK 1
#endif

#if defined(SHOWCASE_BOOST_HDR_OK) && __has_include(<boost/graph/adjacency_list.hpp>) && __has_include(<boost/graph/dijkstra_shortest_paths.hpp>)
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/dijkstra_shortest_paths.hpp>
#define SHOWCASE_BOOST_BGL_OK 1
#endif

namespace ModuleShowcase::BoostUI {

	class BoostShowcasePanel : public wxPanel {
	public:
		BoostShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont),
			  alive_(std::make_shared<std::atomic<bool>>(true)) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			wxString hdrText = "Boost Library Structured Suite";
#ifdef SHOWCASE_BOOST_HDR_OK
			hdrText = wxString::Format("Boost Library Suite (v%d.%d.%d)",
				BOOST_VERSION / 100000, (BOOST_VERSION / 100) % 1000, BOOST_VERSION % 100);
#endif
			auto* hdr = new wxStaticText(this, wxID_ANY, hdrText);
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			nb_ = new wxNotebook(this, wxID_ANY);
			nb_->AddPage(buildTcpTab(nb_), "TCP/IP Server & Client");
			nb_->AddPage(buildSmtpTab(nb_), "Email Sender (SMTP)");
			nb_->AddPage(buildHttpTab(nb_), "HTTP Client & Server");
			nb_->AddPage(buildAlgoTab(nb_), "BigInt / UUID / CRC / Graph");

			root->Add(nb_, 1, wxEXPAND | wxALL, 6);
			SetSizer(root);

			Bind(wxEVT_DESTROY, [this](wxWindowDestroyEvent& e) {
				if (e.GetEventObject() == this) {
					alive_->store(false);
					stopTcpServer();
					stopHttpServer();
				}
				e.Skip();
			});
		}

		~BoostShowcasePanel() override {
			alive_->store(false);
			stopTcpServer();
			stopHttpServer();
		}

	private:
		void appendLog(wxTextCtrl* ctrl, const std::string& line) {
			if (!ctrl) return;
			ctrl->AppendText(wxString::FromUTF8(line + "\n"));
		}

		void appendLogAsync(wxTextCtrl* ctrl, const std::string& line) {
			auto flag = alive_;
			CallAfter([this, flag, ctrl, line]() {
				if (!flag->load() || !ctrl) return;
				ctrl->AppendText(wxString::FromUTF8(line + "\n"));
			});
		}

		// =========================================================================
		// Sub-tab 1: TCP/IP Echo Server & Client
		// =========================================================================
		wxPanel* buildTcpTab(wxWindow* parent) {
			auto* p = new wxPanel(parent);
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* srvRow = new wxBoxSizer(wxHORIZONTAL);
			tcpSrvBtn_ = new wxButton(p, wxID_ANY, "Start Echo Server");
			auto* loopBtn = new wxButton(p, wxID_ANY, "Quick Loopback Self-Test");
			tcpPortIn_ = new wxTextCtrl(p, wxID_ANY, "0", wxDefaultPosition, wxSize(FromDIP(70), -1));
			srvRow->Add(tcpSrvBtn_, 0, wxRIGHT, 6);
			srvRow->Add(new wxStaticText(p, wxID_ANY, "Port (0=auto):"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			srvRow->Add(tcpPortIn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
			srvRow->Add(loopBtn, 0);
			s->Add(srvRow, 0, wxEXPAND | wxALL, 6);

			auto* cliRow = new wxBoxSizer(wxHORIZONTAL);
			tcpHostIn_ = new wxTextCtrl(p, wxID_ANY, "127.0.0.1", wxDefaultPosition, wxSize(FromDIP(115), -1));
			tcpPayloadIn_ = new wxTextCtrl(p, wxID_ANY, "Hello Boost.Asio TCP!");
			auto* sendBtn = new wxButton(p, wxID_ANY, "Send TCP Message");
			cliRow->Add(new wxStaticText(p, wxID_ANY, "Host:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			cliRow->Add(tcpHostIn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			cliRow->Add(new wxStaticText(p, wxID_ANY, "Payload:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			cliRow->Add(tcpPayloadIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			cliRow->Add(sendBtn, 0);
			s->Add(cliRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			tcpLog_ = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			tcpLog_->SetFont(mono_);
			s->Add(tcpLog_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			p->SetSizer(s);

			tcpSrvBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				if (tcpSrvRunning_.load()) stopTcpServer();
				else startTcpServer();
			});
			loopBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runTcpLoopback(); });
			sendBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { sendTcpMessage(); });
			return p;
		}

		void startTcpServer() {
#ifdef SHOWCASE_BOOST_ASIO_OK
			if (tcpSrvRunning_.load()) return;
			unsigned long reqPort = 0;
			tcpPortIn_->GetValue().ToULong(&reqPort);
			try {
				using boost::asio::ip::tcp;
				tcpIo_ = std::make_unique<boost::asio::io_context>();
				tcpAcc_ = std::make_unique<tcp::acceptor>(*tcpIo_, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"),
					static_cast<unsigned short>((std::min)(reqPort, 65535ul))));
				const unsigned short boundPort = tcpAcc_->local_endpoint().port();
				tcpActivePort_.store(boundPort);
				tcpPortIn_->ChangeValue(wxString::Format("%u", boundPort));
				tcpSrvRunning_.store(true);
				tcpSrvBtn_->SetLabel("Stop Echo Server");
				appendLog(tcpLog_, "[Server] Listening on 127.0.0.1:" + std::to_string(boundPort));

				auto flag = alive_;
				tcpThread_ = std::thread([this, flag]() {
					using boost::asio::ip::tcp;
					while (tcpSrvRunning_.load() && flag->load()) {
						boost::system::error_code ec;
						tcp::socket sock(*tcpIo_);
						tcpAcc_->accept(sock, ec);
						if (ec) break;
						char buf[2048];
						const size_t n = sock.read_some(boost::asio::buffer(buf, sizeof(buf)), ec);
						if (!ec && n > 0) {
							const std::string rec(buf, n);
							const std::string reply = "ECHO(" + std::to_string(n) + "B): " + rec;
							boost::asio::write(sock, boost::asio::buffer(reply), ec);
							appendLogAsync(tcpLog_, "[Server] <- " + sock.remote_endpoint().address().to_string() + ": \"" + rec + "\"");
						}
					}
				});
			} catch (const std::exception& ex) {
				appendLog(tcpLog_, std::string("[Server Error] ") + ex.what());
			}
#else
			appendLog(tcpLog_, "Boost.Asio headers not available.");
#endif
		}

		void stopTcpServer() {
#ifdef SHOWCASE_BOOST_ASIO_OK
			tcpSrvRunning_.store(false);
			if (tcpAcc_) {
				boost::system::error_code ec;
				tcpAcc_->close(ec);
			}
			if (tcpThread_.joinable()) tcpThread_.join();
			tcpAcc_.reset();
			tcpIo_.reset();
			if (tcpSrvBtn_ && alive_->load()) tcpSrvBtn_->SetLabel("Start Echo Server");
			if (tcpLog_ && alive_->load()) appendLog(tcpLog_, "[Server] Stopped.");
#endif
		}

		void sendTcpMessage() {
#ifdef SHOWCASE_BOOST_ASIO_OK
			unsigned long pNum = 0;
			tcpPortIn_->GetValue().ToULong(&pNum);
			if (pNum == 0) pNum = tcpActivePort_.load();
			if (pNum == 0) {
				appendLog(tcpLog_, "[Client] Set a valid port or click 'Start Echo Server' first.");
				return;
			}
			const std::string host = std::string(tcpHostIn_->GetValue().utf8_string());
			const std::string payload = std::string(tcpPayloadIn_->GetValue().utf8_string());
			try {
				using boost::asio::ip::tcp;
				boost::asio::io_context io;
				tcp::resolver res(io);
				const auto t0 = std::chrono::steady_clock::now();
				auto eps = res.resolve(host, std::to_string(pNum));
				tcp::socket sock(io);
				boost::asio::connect(sock, eps);
				boost::asio::write(sock, boost::asio::buffer(payload));
				char buf[2048] = {};
				boost::system::error_code ec;
				const size_t n = sock.read_some(boost::asio::buffer(buf, sizeof(buf) - 1), ec);
				const auto dtUs = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
				appendLog(tcpLog_, "[Client] Sent " + std::to_string(payload.size()) + "B to " + host + ":" + std::to_string(pNum)
					+ " | RTT=" + std::to_string(dtUs) + " us | Reply: \"" + std::string(buf, n) + "\"");
			} catch (const std::exception& ex) {
				appendLog(tcpLog_, std::string("[Client Error] ") + ex.what());
			}
#else
			appendLog(tcpLog_, "Boost.Asio headers not available.");
#endif
		}

		void runTcpLoopback() {
#ifdef SHOWCASE_BOOST_ASIO_OK
			try {
				using boost::asio::ip::tcp;
				boost::asio::io_context io;
				tcp::acceptor acc(io, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0));
				const unsigned short port = acc.local_endpoint().port();
				tcp::socket cli(io), srv(io);
				cli.connect(tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), port));
				acc.accept(srv);
				const std::string msg = "ping-boost-asio";
				boost::asio::write(cli, boost::asio::buffer(msg));
				char buf[64] = {};
				const size_t n = srv.read_some(boost::asio::buffer(buf, sizeof(buf) - 1));
				appendLog(tcpLog_, "[Loopback OK] 127.0.0.1:" + std::to_string(port) + " (" + std::to_string(n) + " bytes): \"" + std::string(buf, n) + "\"");
			} catch (const std::exception& ex) {
				appendLog(tcpLog_, std::string("[Loopback Error] ") + ex.what());
			}
#endif
		}

		// =========================================================================
		// Sub-tab 2: Email Sender (SMTP RFC-5321 Client + Built-in Mock Server)
		// =========================================================================
		wxPanel* buildSmtpTab(wxWindow* parent) {
			auto* p = new wxPanel(parent);
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* r1 = new wxBoxSizer(wxHORIZONTAL);
			smtpHostIn_ = new wxTextCtrl(p, wxID_ANY, "127.0.0.1", wxDefaultPosition, wxSize(FromDIP(140), -1));
			smtpPortIn_ = new wxTextCtrl(p, wxID_ANY, "25", wxDefaultPosition, wxSize(FromDIP(60), -1));
			smtpFromIn_ = new wxTextCtrl(p, wxID_ANY, "sender@example.local", wxDefaultPosition, wxSize(FromDIP(160), -1));
			smtpToIn_ = new wxTextCtrl(p, wxID_ANY, "recipient@example.local", wxDefaultPosition, wxSize(FromDIP(160), -1));
			r1->Add(new wxStaticText(p, wxID_ANY, "SMTP Host:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r1->Add(smtpHostIn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			r1->Add(new wxStaticText(p, wxID_ANY, "Port:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r1->Add(smtpPortIn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			r1->Add(new wxStaticText(p, wxID_ANY, "From:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r1->Add(smtpFromIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			r1->Add(new wxStaticText(p, wxID_ANY, "To:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r1->Add(smtpToIn_, 1, wxALIGN_CENTER_VERTICAL);
			s->Add(r1, 0, wxEXPAND | wxALL, 6);

			auto* r2 = new wxBoxSizer(wxHORIZONTAL);
			smtpSubjectIn_ = new wxTextCtrl(p, wxID_ANY, "Boost.Asio Diagnostic Report");
			auto* mockBtn = new wxButton(p, wxID_ANY, "Test Local Mock SMTP (Offline)");
			auto* sendBtn = new wxButton(p, wxID_ANY, "Send via Target SMTP");
			r2->Add(new wxStaticText(p, wxID_ANY, "Subject:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r2->Add(smtpSubjectIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			r2->Add(mockBtn, 0, wxRIGHT, 6);
			r2->Add(sendBtn, 0);
			s->Add(r2, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			smtpBodyIn_ = new wxTextCtrl(p, wxID_ANY, "Hello from wxAppCreator + Boost.Asio SMTP client!\r\nTelemetry status: OK.",
				wxDefaultPosition, wxSize(-1, FromDIP(64)), wxTE_MULTILINE);
			s->Add(smtpBodyIn_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			smtpLog_ = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			smtpLog_->SetFont(mono_);
			s->Add(smtpLog_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			p->SetSizer(s);

			mockBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runSmtpTransaction(true); });
			sendBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runSmtpTransaction(false); });
			return p;
		}

		void runSmtpTransaction(bool useLocalMock) {
#ifdef SHOWCASE_BOOST_ASIO_OK
			using boost::asio::ip::tcp;
			std::string host = std::string(smtpHostIn_->GetValue().utf8_string());
			std::string portStr = std::string(smtpPortIn_->GetValue().utf8_string());
			const std::string from = std::string(smtpFromIn_->GetValue().utf8_string());
			const std::string to = std::string(smtpToIn_->GetValue().utf8_string());
			const std::string subj = std::string(smtpSubjectIn_->GetValue().utf8_string());
			const std::string body = std::string(smtpBodyIn_->GetValue().utf8_string());

			smtpLog_->Clear();
			std::thread mockSrv;
			try {
				boost::asio::io_context mockIo;
				std::unique_ptr<tcp::acceptor> mockAcc;
				if (useLocalMock) {
					mockAcc = std::make_unique<tcp::acceptor>(mockIo, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0));
					const unsigned short mp = mockAcc->local_endpoint().port();
					host = "127.0.0.1";
					portStr = std::to_string(mp);
					appendLog(smtpLog_, "[Mock SMTP] Started local server on 127.0.0.1:" + portStr);
					mockSrv = std::thread([accPtr = mockAcc.get(), &mockIo]() {
						boost::system::error_code ec;
						tcp::socket srv(mockIo);
						accPtr->accept(srv, ec);
						if (ec) return;
						auto tx = [&](const std::string& s) { boost::asio::write(srv, boost::asio::buffer(s), ec); };
						tx("220 localhost.localdomain ESMTP BoostMockSMTP\r\n");
						boost::asio::streambuf sb;
						std::istream is(&sb);
						bool inData = false;
						std::string line;
						while (!ec && boost::asio::read_until(srv, sb, "\r\n", ec) > 0) {
							std::getline(is, line);
							if (!line.empty() && line.back() == '\r') line.pop_back();
							if (inData) {
								if (line == ".") {
									inData = false;
									tx("250 2.0.0 Ok: queued cleanly by BoostMockSMTP\r\n");
								}
								continue;
							}
							if (line.rfind("EHLO", 0) == 0 || line.rfind("HELO", 0) == 0) tx("250-localhost Hello\r\n250 SIZE 10485760\r\n");
							else if (line.rfind("MAIL FROM", 0) == 0) tx("250 2.1.0 Sender OK\r\n");
							else if (line.rfind("RCPT TO", 0) == 0) tx("250 2.1.5 Recipient OK\r\n");
							else if (line == "DATA") { inData = true; tx("354 Start mail input; end with <CRLF>.<CRLF>\r\n"); }
							else if (line == "QUIT") { tx("221 2.0.0 Bye\r\n"); break; }
							else tx("250 OK\r\n");
						}
					});
				}

				boost::asio::io_context io;
				tcp::resolver res(io);
				tcp::socket sock(io);
				boost::asio::connect(sock, res.resolve(host, portStr));
				boost::asio::streambuf sb;
				std::istream is(&sb);

				auto readReply = [&](std::string& codeOut) {
					std::string full;
					std::string ln;
					while (boost::asio::read_until(sock, sb, "\r\n") > 0) {
						std::getline(is, ln);
						if (!ln.empty() && ln.back() == '\r') ln.pop_back();
						full += ln + "\n";
						if (ln.size() >= 4 && ln[3] == ' ') { codeOut = ln.substr(0, 3); break; }
						if (ln.size() < 4) break;
					}
					appendLog(smtpLog_, "S: " + full);
				};
				auto sendCmd = [&](const std::string& cmd, std::string& codeOut) {
					appendLog(smtpLog_, "C: " + cmd);
					boost::asio::write(sock, boost::asio::buffer(cmd + "\r\n"));
					readReply(codeOut);
				};

				std::string code;
				readReply(code);
				sendCmd("EHLO wxAppCreator.local", code);
				sendCmd("MAIL FROM:<" + from + ">", code);
				sendCmd("RCPT TO:<" + to + ">", code);
				sendCmd("DATA", code);
				if (code == "354") {
					std::ostringstream msg;
					msg << "From: <" << from << ">\r\n"
					    << "To: <" << to << ">\r\n"
					    << "Subject: " << subj << "\r\n"
					    << "MIME-Version: 1.0\r\n"
					    << "Content-Type: text/plain; charset=UTF-8\r\n\r\n"
					    << body << "\r\n.\r\n";
					appendLog(smtpLog_, "C: [Sending RFC-5322 message headers & body...]");
					boost::asio::write(sock, boost::asio::buffer(msg.str()));
					readReply(code);
				}
				sendCmd("QUIT", code);
			} catch (const std::exception& ex) {
				appendLog(smtpLog_, std::string("[SMTP Error] ") + ex.what());
			}
			if (mockSrv.joinable()) mockSrv.join();
#else
			appendLog(smtpLog_, "Boost.Asio headers not available.");
#endif
		}

		// =========================================================================
		// Sub-tab 3: HTTP Client & Server (Boost.Asio)
		// =========================================================================
		wxPanel* buildHttpTab(wxWindow* parent) {
			auto* p = new wxPanel(parent);
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* r1 = new wxBoxSizer(wxHORIZONTAL);
			httpSrvBtn_ = new wxButton(p, wxID_ANY, "Start Local HTTP Server");
			httpHostIn_ = new wxTextCtrl(p, wxID_ANY, "127.0.0.1", wxDefaultPosition, wxSize(FromDIP(115), -1));
			httpPortIn_ = new wxTextCtrl(p, wxID_ANY, "0", wxDefaultPosition, wxSize(FromDIP(60), -1));
			httpPathIn_ = new wxTextCtrl(p, wxID_ANY, "/status", wxDefaultPosition, wxSize(FromDIP(110), -1));
			auto* getBtn = new wxButton(p, wxID_ANY, "Send HTTP GET");
			r1->Add(httpSrvBtn_, 0, wxRIGHT, 8);
			r1->Add(new wxStaticText(p, wxID_ANY, "Host:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 3);
			r1->Add(httpHostIn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);
			r1->Add(new wxStaticText(p, wxID_ANY, "Port:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 3);
			r1->Add(httpPortIn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);
			r1->Add(new wxStaticText(p, wxID_ANY, "Path:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 3);
			r1->Add(httpPathIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			r1->Add(getBtn, 0);
			s->Add(r1, 0, wxEXPAND | wxALL, 6);

			httpLog_ = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			httpLog_->SetFont(mono_);
			s->Add(httpLog_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			p->SetSizer(s);

			httpSrvBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				if (httpSrvRunning_.load()) stopHttpServer();
				else startHttpServer();
			});
			getBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { sendHttpGet(); });
			return p;
		}

		void startHttpServer() {
#ifdef SHOWCASE_BOOST_ASIO_OK
			if (httpSrvRunning_.load()) return;
			unsigned long reqPort = 0;
			httpPortIn_->GetValue().ToULong(&reqPort);
			try {
				using boost::asio::ip::tcp;
				httpIo_ = std::make_unique<boost::asio::io_context>();
				httpAcc_ = std::make_unique<tcp::acceptor>(*httpIo_, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"),
					static_cast<unsigned short>((std::min)(reqPort, 65535ul))));
				const unsigned short boundPort = httpAcc_->local_endpoint().port();
				httpActivePort_.store(boundPort);
				httpPortIn_->ChangeValue(wxString::Format("%u", boundPort));
				httpSrvRunning_.store(true);
				httpSrvBtn_->SetLabel("Stop Local HTTP Server");
				appendLog(httpLog_, "[HTTP Server] Listening at http://127.0.0.1:" + std::to_string(boundPort) + "/status");

				auto flag = alive_;
				httpThread_ = std::thread([this, flag]() {
					using boost::asio::ip::tcp;
					while (httpSrvRunning_.load() && flag->load()) {
						boost::system::error_code ec;
						tcp::socket sock(*httpIo_);
						httpAcc_->accept(sock, ec);
						if (ec) break;
						boost::asio::streambuf sb;
						boost::asio::read_until(sock, sb, "\r\n\r\n", ec);
						std::istream is(&sb);
						std::string reqLine;
						std::getline(is, reqLine);
						const std::string body = "{\n  \"server\": \"Boost.Asio HTTP/1.1\",\n  \"boost_version\": "
							+ std::to_string(BOOST_VERSION) + ",\n  \"request\": \"" + reqLine.substr(0, 64) + "\"\n}\n";
						std::ostringstream resp;
						resp << "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
						     << body.size() << "\r\nConnection: close\r\n\r\n" << body;
						boost::asio::write(sock, boost::asio::buffer(resp.str()), ec);
					}
				});
			} catch (const std::exception& ex) {
				appendLog(httpLog_, std::string("[HTTP Server Error] ") + ex.what());
			}
#endif
		}

		void stopHttpServer() {
#ifdef SHOWCASE_BOOST_ASIO_OK
			httpSrvRunning_.store(false);
			if (httpAcc_) {
				boost::system::error_code ec;
				httpAcc_->close(ec);
			}
			if (httpThread_.joinable()) httpThread_.join();
			httpAcc_.reset();
			httpIo_.reset();
			if (httpSrvBtn_ && alive_->load()) httpSrvBtn_->SetLabel("Start Local HTTP Server");
			if (httpLog_ && alive_->load()) appendLog(httpLog_, "[HTTP Server] Stopped.");
#endif
		}

		void sendHttpGet() {
#ifdef SHOWCASE_BOOST_ASIO_OK
			unsigned long pNum = 0;
			httpPortIn_->GetValue().ToULong(&pNum);
			if (pNum == 0) pNum = httpActivePort_.load();
			if (pNum == 0) {
				appendLog(httpLog_, "[HTTP Client] Start the local HTTP server or specify a target port first.");
				return;
			}
			const std::string host = std::string(httpHostIn_->GetValue().utf8_string());
			std::string path = std::string(httpPathIn_->GetValue().utf8_string());
			if (path.empty() || path[0] != '/') path = "/" + path;
			try {
				using boost::asio::ip::tcp;
				boost::asio::io_context io;
				tcp::resolver res(io);
				const auto t0 = std::chrono::steady_clock::now();
				tcp::socket sock(io);
				boost::asio::connect(sock, res.resolve(host, std::to_string(pNum)));
				std::ostringstream req;
				req << "GET " << path << " HTTP/1.1\r\nHost: " << host << "\r\nConnection: close\r\n\r\n";
				boost::asio::write(sock, boost::asio::buffer(req.str()));
				std::string raw;
				char buf[2048];
				boost::system::error_code ec;
				while (true) {
					const size_t n = sock.read_some(boost::asio::buffer(buf, sizeof(buf)), ec);
					if (n > 0) raw.append(buf, n);
					if (ec) break;
				}
				const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
				std::ostringstream out;
				out << "[HTTP GET http://" << host << ":" << pNum << path << " | " << std::fixed << std::setprecision(2) << ms << " ms]\n"
				    << raw << "\n----------------------------------------\n";
				httpLog_->AppendText(wxString::FromUTF8(out.str()));
			} catch (const std::exception& ex) {
				appendLog(httpLog_, std::string("[HTTP Client Error] ") + ex.what());
			}
#endif
		}

		// =========================================================================
		// Sub-tab 4: BigInt, UUID, CRC & BGL Dijkstra Shortest Path
		// =========================================================================
		wxPanel* buildAlgoTab(wxWindow* parent) {
			auto* p = new wxPanel(parent);
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* r1 = new wxBoxSizer(wxHORIZONTAL);
			algoNIn_ = new wxTextCtrl(p, wxID_ANY, "60", wxDefaultPosition, wxSize(FromDIP(65), -1));
			algoTextIn_ = new wxTextCtrl(p, wxID_ANY, "wxAppCreator + Boost Benchmark");
			auto* runBtn = new wxButton(p, wxID_ANY, "Run All Header-Only Boost Demos");
			r1->Add(new wxStaticText(p, wxID_ANY, "N (Factorial/Fib):"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r1->Add(algoNIn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			r1->Add(new wxStaticText(p, wxID_ANY, "CRC Input:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r1->Add(algoTextIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			r1->Add(runBtn, 0);
			s->Add(r1, 0, wxEXPAND | wxALL, 6);

			algoLog_ = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			algoLog_->SetFont(mono_);
			s->Add(algoLog_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			p->SetSizer(s);

			runBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runAlgoDemos(); });
			return p;
		}

		void runAlgoDemos() {
			std::ostringstream ss;
			unsigned long nVal = 60;
			algoNIn_->GetValue().ToULong(&nVal);
			const unsigned int nClamp = static_cast<unsigned int>(std::clamp(nVal, 1ul, 250ul));
			const std::string text = std::string(algoTextIn_->GetValue().utf8_string());

#ifdef SHOWCASE_BOOST_MP_OK
			{
				boost::multiprecision::cpp_int fact = 1;
				for (unsigned int i = 2; i <= nClamp; ++i) fact *= i;
				boost::multiprecision::cpp_int a = 0, b = 1;
				for (unsigned int i = 0; i < nClamp; ++i) { auto t = a + b; a = b; b = t; }
				const boost::multiprecision::cpp_dec_float_50 sqrt2 =
					boost::multiprecision::sqrt(boost::multiprecision::cpp_dec_float_50(2));
				ss << "[Boost.Multiprecision]\n"
				   << "  " << nClamp << "! = " << fact << "\n"
				   << "  Fib(" << nClamp << ") = " << a << "\n"
				   << "  sqrt(2) [50 digits] = " << std::setprecision(50) << sqrt2 << "\n\n";
			}
#endif
#ifdef SHOWCASE_BOOST_UUID_OK
			{
				boost::uuids::random_generator gen;
				ss << "[Boost.UUID]\n"
				   << "  UUID #1: " << boost::uuids::to_string(gen()) << "\n"
				   << "  UUID #2: " << boost::uuids::to_string(gen()) << "\n\n";
			}
#endif
#ifdef SHOWCASE_BOOST_CRC_OK
			{
				boost::crc_32_type crc32;
				crc32.process_bytes(text.data(), text.size());
				boost::crc_ccitt_type crc16;
				crc16.process_bytes(text.data(), text.size());
				ss << "[Boost.CRC]\n"
				   << "  Input: \"" << text << "\"\n"
				   << "  CRC-32    = 0x" << std::hex << std::uppercase << crc32.checksum() << "\n"
				   << "  CRC-CCITT = 0x" << crc16.checksum() << std::dec << "\n\n";
			}
#endif
#ifdef SHOWCASE_BOOST_ALGO_OK
			{
				std::vector<std::string> tokens;
				boost::split(tokens, text, boost::is_any_of(" ,+/"), boost::token_compress_on);
				ss << "[Boost.Algorithm.String] Split tokens (" << tokens.size() << "): ";
				for (size_t i = 0; i < tokens.size(); ++i) {
					if (i > 0) ss << " | ";
					ss << boost::to_upper_copy(tokens[i]);
				}
				ss << "\n\n";
			}
#endif
#ifdef SHOWCASE_BOOST_BGL_OK
			{
				using Graph = boost::adjacency_list<boost::vecS, boost::vecS, boost::directedS,
					boost::no_property, boost::property<boost::edge_weight_t, int>>;
				Graph g(6);
				const std::pair<int, int> edges[] = { {0,1},{0,2},{1,2},{1,3},{2,4},{3,4},{3,5},{4,5} };
				const int weights[] =               {  4,    2,    1,    5,    8,    2,    6,    3   };
				for (size_t i = 0; i < 8; ++i) boost::add_edge(edges[i].first, edges[i].second, weights[i], g);
				std::vector<int> dist(6, 0);
				std::vector<int> pred(6, 0);
				boost::dijkstra_shortest_paths(g, 0,
					boost::predecessor_map(&pred[0]).distance_map(&dist[0]));
				ss << "[Boost.Graph Dijkstra (source Node 0 -> 5)]\n";
				for (int v = 0; v < 6; ++v) {
					ss << "  Node " << v << ": dist=" << dist[v] << " (prev=" << pred[v] << ")\n";
				}
			}
#endif
			algoLog_->SetValue(wxString::FromUTF8(ss.str()));
		}

		wxColour accent_;
		wxFont mono_;
		std::shared_ptr<std::atomic<bool>> alive_;
		wxNotebook* nb_ = nullptr;

		// TCP/IP widgets + background server
		wxButton* tcpSrvBtn_ = nullptr;
		wxTextCtrl* tcpPortIn_ = nullptr;
		wxTextCtrl* tcpHostIn_ = nullptr;
		wxTextCtrl* tcpPayloadIn_ = nullptr;
		wxTextCtrl* tcpLog_ = nullptr;
		std::atomic<bool> tcpSrvRunning_{ false };
		std::atomic<unsigned short> tcpActivePort_{ 0 };
#ifdef SHOWCASE_BOOST_ASIO_OK
		std::unique_ptr<boost::asio::io_context> tcpIo_;
		std::unique_ptr<boost::asio::ip::tcp::acceptor> tcpAcc_;
#endif
		std::thread tcpThread_;

		// SMTP widgets
		wxTextCtrl* smtpHostIn_ = nullptr;
		wxTextCtrl* smtpPortIn_ = nullptr;
		wxTextCtrl* smtpFromIn_ = nullptr;
		wxTextCtrl* smtpToIn_ = nullptr;
		wxTextCtrl* smtpSubjectIn_ = nullptr;
		wxTextCtrl* smtpBodyIn_ = nullptr;
		wxTextCtrl* smtpLog_ = nullptr;

		// HTTP widgets + background server
		wxButton* httpSrvBtn_ = nullptr;
		wxTextCtrl* httpHostIn_ = nullptr;
		wxTextCtrl* httpPortIn_ = nullptr;
		wxTextCtrl* httpPathIn_ = nullptr;
		wxTextCtrl* httpLog_ = nullptr;
		std::atomic<bool> httpSrvRunning_{ false };
		std::atomic<unsigned short> httpActivePort_{ 0 };
#ifdef SHOWCASE_BOOST_ASIO_OK
		std::unique_ptr<boost::asio::io_context> httpIo_;
		std::unique_ptr<boost::asio::ip::tcp::acceptor> httpAcc_;
#endif
		std::thread httpThread_;

		// Algo widgets
		wxTextCtrl* algoNIn_ = nullptr;
		wxTextCtrl* algoTextIn_ = nullptr;
		wxTextCtrl* algoLog_ = nullptr;
	};

} // namespace ModuleShowcase::BoostUI
