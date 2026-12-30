#pragma once

// Showcase panel for Embedded HTTP, IPC & Distributed Protocols:
//   cpp-httplib, NNG, ZeroMQ (libzmq + cppzmq), IXWebSocket, Paho MQTT, gRPC.

#if defined(_WIN32) && !defined(WIN32_LEAN_AND_MEAN)
#define WIN32_LEAN_AND_MEAN
#endif

#include <chrono>
#include <cstring>
#include <sstream>
#include <string>
#include <thread>

#include <wx/button.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable: 4100 4127 4146 4244 4245 4267 4458 4702 4706 4996)
#endif

#if defined(APP_WITH_CPP_HTTPLIB) && (!defined(_WIN32) || !defined(_WINSOCKAPI_) || defined(_WINSOCK2API_)) && __has_include(<httplib.h>)
#include <httplib.h>
#define SHOWCASE_HAS_HTTPLIB 1
#endif

#if defined(APP_WITH_NNG) && __has_include(<nng/nng.h>) && __has_include(<nng/protocol/reqrep0/req.h>) && __has_include(<nng/protocol/reqrep0/rep.h>)
#include <nng/nng.h>
#include <nng/protocol/reqrep0/rep.h>
#include <nng/protocol/reqrep0/req.h>
#define SHOWCASE_HAS_NNG 1
#endif

#if defined(APP_WITH_ZEROMQ) && __has_include(<zmq.hpp>)
#include <zmq.hpp>
#define SHOWCASE_HAS_ZEROMQ 1
#endif

#if defined(APP_WITH_IXWEBSOCKET) && (!defined(_WIN32) || !defined(_WINSOCKAPI_) || defined(_WINSOCK2API_)) && __has_include(<ixwebsocket/IXWebSocket.h>)
#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#define SHOWCASE_HAS_IXWS 1
#endif

#if defined(APP_WITH_PAHO_MQTT) && __has_include(<mqtt/async_client.h>)
#include <mqtt/async_client.h>
#define SHOWCASE_HAS_MQTT 1
#endif

#if defined(APP_WITH_GRPC) && defined(APP_USE_GRPC_BRIDGE) && defined(_WIN32)
#include <wx/dynlib.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#define SHOWCASE_HAS_GRPC_BRIDGE 1
#elif defined(APP_WITH_GRPC) && (!defined(_WIN32) || !defined(_WINSOCKAPI_) || defined(_WINSOCK2API_)) && __has_include(<grpcpp/grpcpp.h>)
#include <grpcpp/grpcpp.h>
#define SHOWCASE_HAS_GRPC 1
#endif

#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ModuleShowcase::NetIpcUI {

	class NetIpcShowcasePanel : public wxPanel {
	public:
		NetIpcShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* hdr = new wxStaticText(this, wxID_ANY,
				"HTTP / RPC / IPC Messaging (cpp-httplib, NNG, ZeroMQ, IXWebSocket, Paho MQTT, gRPC)");
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			auto* bar = new wxBoxSizer(wxHORIZONTAL);
			auto* allBtn = new wxButton(this, wxID_ANY, "Run All Net/IPC Demos");
			auto* httpBtn = new wxButton(this, wxID_ANY, "cpp-httplib Loopback");
			auto* ipcBtn = new wxButton(this, wxID_ANY, "NNG + ZeroMQ Inproc");
			auto* protoBtn = new wxButton(this, wxID_ANY, "IXWebSocket / MQTT / gRPC");
			bar->Add(allBtn, 0, wxRIGHT, 6);
			bar->Add(httpBtn, 0, wxRIGHT, 6);
			bar->Add(ipcBtn, 0, wxRIGHT, 6);
			bar->Add(protoBtn, 0);
			root->Add(bar, 0, wxEXPAND | wxALL, 6);

			out_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			out_->SetFont(mono_);
			root->Add(out_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			SetSizer(root);

			allBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runAll(); });
			httpBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runHttpDemo())); });
			ipcBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runIpcDemo())); });
			protoBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runProtoInfo())); });

			runAll();
		}

	private:
		void runAll() {
			std::ostringstream ss;
			ss << runHttpDemo() << "\n" << runIpcDemo() << "\n" << runProtoInfo();
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		std::string runHttpDemo() const {
			std::ostringstream ss;
			ss << "=== cpp-httplib Loopback ===\n";
#ifdef SHOWCASE_HAS_HTTPLIB
			httplib::Server srv;
			srv.Get("/health", [](const httplib::Request&, httplib::Response& res) {
				res.set_content("{\"status\":\"ok\",\"engine\":\"cpp-httplib\"}", "application/json");
			});
			const int port = srv.bind_to_any_port("127.0.0.1");
			if (port > 0) {
				std::thread th([&srv]() { srv.listen_after_bind(); });
				std::this_thread::sleep_for(std::chrono::milliseconds(20));
				httplib::Client cli("127.0.0.1", port);
				cli.set_connection_timeout(1, 0);
				if (auto res = cli.Get("/health")) {
					ss << "[cpp-httplib] GET http://127.0.0.1:" << port << "/health -> HTTP " << res->status
					   << " body=" << res->body << "\n";
				}
				else {
					ss << "[cpp-httplib] Client request failed on port " << port << "\n";
				}
				srv.stop();
				th.join();
			}
			else {
				ss << "[cpp-httplib] bind_to_any_port failed\n";
			}
#else
			ss << "[cpp-httplib] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runIpcDemo() const {
			std::ostringstream ss;
			ss << "=== IPC Brokers (NNG & ZeroMQ) ===\n";
#ifdef SHOWCASE_HAS_NNG
			{
				nng_socket rep{}, req{};
				const char* addr = "inproc://wac_nng_demo";
				if (nng_rep0_open(&rep) == 0 && nng_req0_open(&req) == 0 &&
					nng_listen(rep, addr, nullptr, 0) == 0 && nng_dial(req, addr, nullptr, 0) == 0) {
					const char* msg = "PING-NNG";
					nng_send(req, const_cast<char*>(msg), std::strlen(msg), 0);
					char* buf = nullptr;
					size_t sz = 0;
					if (nng_recv(rep, &buf, &sz, NNG_FLAG_ALLOC) == 0) {
						const std::string got(buf, sz);
						nng_free(buf, sz);
						const std::string reply = got + "->PONG";
						nng_send(rep, const_cast<char*>(reply.data()), reply.size(), 0);
						char* rbuf = nullptr;
						size_t rsz = 0;
						if (nng_recv(req, &rbuf, &rsz, NNG_FLAG_ALLOC) == 0) {
							ss << "[NNG " << nng_version() << "] inproc REQ/REP roundtrip -> '"
							   << std::string(rbuf, rsz) << "'\n";
							nng_free(rbuf, rsz);
						}
					}
					nng_close(req);
					nng_close(rep);
				}
			}
#else
			ss << "[NNG] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_ZEROMQ
			{
				int maj = 0, min = 0, pat = 0;
				zmq::version(&maj, &min, &pat);
				zmq::context_t ctx(1);
				zmq::socket_t rep(ctx, zmq::socket_type::rep);
				zmq::socket_t req(ctx, zmq::socket_type::req);
				rep.bind("inproc://wac_zmq_demo");
				req.connect("inproc://wac_zmq_demo");
				req.send(zmq::str_buffer("HELLO-ZMQ"), zmq::send_flags::none);
				zmq::message_t inMsg;
				if (rep.recv(inMsg, zmq::recv_flags::none)) {
					const std::string echo = inMsg.to_string() + "+ACK";
					rep.send(zmq::buffer(echo), zmq::send_flags::none);
					zmq::message_t outMsg;
					if (req.recv(outMsg, zmq::recv_flags::none)) {
						ss << "[ZeroMQ " << maj << "." << min << "." << pat << "] inproc roundtrip -> '"
						   << outMsg.to_string() << "'\n";
					}
				}
			}
#else
			ss << "[ZeroMQ] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runProtoInfo() const {
			std::ostringstream ss;
			ss << "=== WebSocket / MQTT / gRPC ===\n";
#ifdef SHOWCASE_HAS_IXWS
			ix::initNetSystem();
			{
				ix::WebSocket ws;
				ws.setUrl("ws://127.0.0.1:0/ws");
				ws.setPingInterval(30);
				ss << "[IXWebSocket] NetSystem initialized, url=" << ws.getUrl()
				   << " reconnect=" << (ws.isAutomaticReconnectionEnabled() ? "on" : "off")
				   << " ping=" << ws.getPingInterval() << "s\n";
			}
			ix::uninitNetSystem();
#else
			ss << "[IXWebSocket] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_MQTT
			{
				auto msg = mqtt::make_message("sensors/temp", "23.5 C", 1, true);
				ss << "[Paho MQTT C++] QoS-" << msg->get_qos()
				   << " retained=" << (msg->is_retained() ? "true" : "false")
				   << " topic='" << msg->get_topic() << "' (" << msg->get_payload_str() << ")\n";
			}
#else
			ss << "[Paho MQTT C++] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_GRPC_BRIDGE
			{
				const wxString exeDir = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
				wxDynamicLibrary dll;
				if (!exeDir.empty()) dll.Load(exeDir + wxFILE_SEP_PATH + "GrpcBridge.dll", wxDL_VERBATIM);
				if (!dll.IsLoaded()) dll.Load("GrpcBridge.dll", wxDL_VERBATIM);
				using ProbeFn = int (*)(char*, int);
				auto fn = dll.IsLoaded() ? reinterpret_cast<ProbeFn>(dll.GetSymbol("wxAppGrpcProbe")) : nullptr;
				if (fn) {
					char buf[512] = {};
					fn(buf, static_cast<int>(sizeof(buf)));
					ss << buf;
					dll.Detach();
				} else {
					ss << "[gRPC] GrpcBridge.dll not found\n";
				}
			}
#elif defined(SHOWCASE_HAS_GRPC)
			{
				grpc::ChannelArguments args;
				args.SetMaxReceiveMessageSize(16 * 1024 * 1024);
				auto ch = grpc::CreateCustomChannel("127.0.0.1:50051", grpc::InsecureChannelCredentials(), args);
				ss << "[gRPC " << grpc::Version() << "] channel created (state=" << static_cast<int>(ch->GetState(false)) << ")\n";
			}
#else
			ss << "[gRPC] not enabled/installed\n";
#endif
			return ss.str();
		}

		wxColour accent_;
		wxFont mono_;
		wxTextCtrl* out_ = nullptr;
	};

} // namespace ModuleShowcase::NetIpcUI
