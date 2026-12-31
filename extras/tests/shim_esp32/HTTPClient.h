#pragma once
#include "WiFiClient.h"

class HTTPClient {
 public:
  ~HTTPClient() { close(); }
  void setReuse(bool reuse) { reuse_ = reuse; }
  void setTimeout(uint16_t) {}
  bool begin(WiFiClient& client, const String& url) {
    client_ = &client;
    url_ = url;
    return true;
  }
  void addHeader(const char*, const String&) {}
  void collectHeaders(const char**, size_t) {}
  String header(const char*) { return String(); }
  int POST(const String& body) {
    connect();
    auto& board = board::state();
    if (board.server) {
      board.requests.push_back(url_);
      return board.server(url_, body, response_);
    }
    board.requests.push_back(url_);
    board::pass(board.requestMs);
    if (url_.find("/ota/events") != std::string::npos) {
      const size_t at = body.find("\"event_type\":\"") + 14;
      board.events.push_back(body.substr(at, body.find('"', at) - at));
      return 200;
    }
    return board.offer.empty() ? 204 : 200;
  }
  int GET() {
    connect();
    if (board::state().server) {
      board::state().requests.push_back(url_);
      return board::state().server(url_, "", response_);
    }
    board::state().requests.push_back(url_);
    board::pass(board::state().requestMs);
    client_->open();
    return 200;
  }
  String getString() { return board::state().server ? String(response_) : String(board::state().offer); }
  WiFiClient* getStreamPtr() { return client_; }
  bool connected() { return true; }
  // As the real one: a connection that may be used again stays open.
  void end() {
    if (!reuse_) close();
  }
  static String errorToString(int) { return "error"; }

 private:
  void connect() {
    auto& board = board::state();
    if (!open_) ++board.openConnections;
    open_ = true;
    if (board.openConnections > board.mostConnections) board.mostConnections = board.openConnections;
  }
  void close() {
    if (open_) --board::state().openConnections;
    open_ = false;
  }
  bool open_ = false, reuse_ = true;
  WiFiClient* client_ = nullptr;
  String url_;
  std::string response_;
};
