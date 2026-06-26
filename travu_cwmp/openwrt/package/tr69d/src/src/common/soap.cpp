#include "travu/soap.hpp"

#include "travu/string_util.hpp"

#include <libxml/parser.h>
#include <libxml/tree.h>

#include <chrono>
#include <algorithm>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <set>
#include <sstream>

namespace travu {
namespace {

std::string xml_escape(const std::string& value) {
  std::string out;
  for (char c : value) {
    switch (c) {
      case '&':
        out += "&amp;";
        break;
      case '<':
        out += "&lt;";
        break;
      case '>':
        out += "&gt;";
        break;
      case '"':
        out += "&quot;";
        break;
      case '\'':
        out += "&apos;";
        break;
      default:
        out += c;
        break;
    }
  }
  return out;
}

std::string envelope_open(const std::string& id) {
  std::ostringstream out;
  out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
      << "<soap-env:Envelope "
      << "xmlns:soap-env=\"http://schemas.xmlsoap.org/soap/envelope/\" "
      << "xmlns:soap-enc=\"http://schemas.xmlsoap.org/soap/encoding/\" "
      << "xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\" "
      << "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
      << "xmlns:cwmp=\"urn:dslforum-org:cwmp-1-2\">"
      << "<soap-env:Header><cwmp:ID soap-env:mustUnderstand=\"1\">" << xml_escape(id)
      << "</cwmp:ID></soap-env:Header><soap-env:Body>";
  return out.str();
}

std::string envelope_close() { return "</soap-env:Body></soap-env:Envelope>"; }

xmlNodePtr first_child_local(xmlNodePtr node, const char* local) {
  if (!node) return nullptr;
  for (xmlNodePtr cur = node->children; cur; cur = cur->next) {
    if (cur->type == XML_ELEMENT_NODE && xmlStrcmp(cur->name, BAD_CAST local) == 0) {
      return cur;
    }
  }
  return nullptr;
}

xmlNodePtr find_first_local(xmlNodePtr node, const char* local) {
  if (!node) return nullptr;
  if (node->type == XML_ELEMENT_NODE && xmlStrcmp(node->name, BAD_CAST local) == 0) {
    return node;
  }
  for (xmlNodePtr cur = node->children; cur; cur = cur->next) {
    if (xmlNodePtr found = find_first_local(cur, local)) return found;
  }
  return nullptr;
}

std::string node_text(xmlNodePtr node) {
  if (!node) return "";
  xmlChar* content = xmlNodeGetContent(node);
  if (!content) return "";
  std::string out(reinterpret_cast<char*>(content));
  xmlFree(content);
  return out;
}

void collect_local_text(xmlNodePtr node, const char* local, std::vector<std::string>* values) {
  if (!node) return;
  if (node->type == XML_ELEMENT_NODE && xmlStrcmp(node->name, BAD_CAST local) == 0) {
    values->push_back(node_text(node));
  }
  for (xmlNodePtr cur = node->children; cur; cur = cur->next) {
    collect_local_text(cur, local, values);
  }
}

std::string value_xml(const Parameter& p) {
  std::ostringstream out;
  std::string type = p.type.empty() ? "xsd:string" : p.type;
  out << "<ParameterValueStruct><Name>" << xml_escape(p.path) << "</Name><Value xsi:type=\""
      << xml_escape(type) << "\">" << xml_escape(p.value) << "</Value></ParameterValueStruct>";
  return out.str();
}

bool bool_text(const std::string& value) {
  std::string lowered = trim(value);
  std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return lowered == "1" || lowered == "true" || lowered == "yes" || lowered == "on";
}

bool parameter_matches(const std::string& requested, const std::string& actual) {
  if (requested.empty() || requested == actual) return true;
  if (requested.back() == '.') return actual.rfind(requested, 0) == 0;
  return false;
}

struct ParameterInfo {
  std::string name;
  bool writable = false;
};

std::vector<ParameterInfo> parameter_infos(const std::map<std::string, Parameter>& values,
                                           const std::string& parameter_path,
                                           bool next_level) {
  std::vector<ParameterInfo> infos;
  std::set<std::string> seen;

  for (const auto& [path, parameter] : values) {
    if (!parameter_matches(parameter_path, path)) continue;

    std::string name = path;
    bool writable = parameter.writable;
    if (next_level) {
      std::string remaining = parameter_path.empty() ? path : path.substr(parameter_path.size());
      if (!parameter_path.empty() && path == parameter_path) {
        remaining.clear();
      }
      size_t dot = remaining.find('.');
      if (dot != std::string::npos) {
        name = parameter_path + remaining.substr(0, dot + 1);
        writable = false;
      }
    }

    if (seen.insert(name).second) infos.push_back({name, writable});
  }

  return infos;
}

std::string parameter_info_xml(const ParameterInfo& info) {
  std::ostringstream out;
  out << "<ParameterInfoStruct><Name>" << xml_escape(info.name) << "</Name><Writable>"
      << (info.writable ? "1" : "0") << "</Writable></ParameterInfoStruct>";
  return out.str();
}

std::string event_xml(const std::string& event, const std::string& command_key = "") {
  return "<EventStruct><EventCode>" + xml_escape(event) + "</EventCode><CommandKey>" +
         xml_escape(command_key) + "</CommandKey></EventStruct>";
}

std::string param_value(const std::vector<Parameter>& params, const std::string& path,
                        const std::string& fallback) {
  for (const auto& p : params) {
    if (p.path == path) return p.value;
  }
  return fallback;
}

}  // namespace

std::string now_iso8601() {
  auto now = std::chrono::system_clock::now();
  std::time_t now_time = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
  gmtime_r(&now_time, &tm);
  std::ostringstream out;
  out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
  return out.str();
}

std::string build_inform(const std::vector<std::string>& events,
                         const std::vector<Parameter>& params, int retry_count) {
  std::ostringstream out;
  out << envelope_open("inform-" + std::to_string(std::time(nullptr)));
  out << "<cwmp:Inform>";
  out << "<DeviceId>";
  out << "<Manufacturer>"
      << xml_escape(param_value(params, "Device.DeviceInfo.Manufacturer", "TRAVU")) << "</Manufacturer>";
  out << "<OUI>" << xml_escape(param_value(params, "Device.DeviceInfo.ManufacturerOUI", "A1B2C3"))
      << "</OUI>";
  out << "<ProductClass>"
      << xml_escape(param_value(params, "Device.DeviceInfo.ProductClass", "RPI4-OPENWRT"))
      << "</ProductClass>";
  out << "<SerialNumber>"
      << xml_escape(param_value(params, "Device.DeviceInfo.SerialNumber", "TRAVU-RPI4-0001"))
      << "</SerialNumber>";
  out << "</DeviceId>";
  out << "<Event soap-enc:arrayType=\"cwmp:EventStruct[" << events.size() << "]\">";
  for (const auto& event : events) out << event_xml(event);
  out << "</Event>";
  out << "<MaxEnvelopes>1</MaxEnvelopes><CurrentTime>" << now_iso8601()
      << "</CurrentTime><RetryCount>" << retry_count << "</RetryCount>";
  out << "<ParameterList soap-enc:arrayType=\"cwmp:ParameterValueStruct[" << params.size()
      << "]\">";
  for (const auto& p : params) out << value_xml(p);
  out << "</ParameterList>";
  out << "</cwmp:Inform>";
  out << envelope_close();
  return out.str();
}

std::string build_empty_envelope(const std::string& id) { return envelope_open(id) + envelope_close(); }

std::string build_get_parameter_values_response(
    const std::string& id, const std::map<std::string, Parameter>& values) {
  std::ostringstream out;
  out << envelope_open(id) << "<cwmp:GetParameterValuesResponse><ParameterList soap-enc:arrayType=\"cwmp:ParameterValueStruct["
      << values.size() << "]\">";
  for (const auto& [_, p] : values) out << value_xml(p);
  out << "</ParameterList></cwmp:GetParameterValuesResponse>" << envelope_close();
  return out.str();
}

std::string build_get_parameter_names_response(
    const std::string& id, const std::map<std::string, Parameter>& values,
    const std::string& parameter_path, bool next_level) {
  auto infos = parameter_infos(values, parameter_path, next_level);
  std::ostringstream out;
  out << envelope_open(id)
      << "<cwmp:GetParameterNamesResponse><ParameterList soap-enc:arrayType=\"cwmp:ParameterInfoStruct["
      << infos.size() << "]\">";
  for (const auto& info : infos) out << parameter_info_xml(info);
  out << "</ParameterList></cwmp:GetParameterNamesResponse>" << envelope_close();
  return out.str();
}

std::string build_set_parameter_values_response(const std::string& id, int status) {
  std::ostringstream out;
  out << envelope_open(id) << "<cwmp:SetParameterValuesResponse><Status>" << status
      << "</Status></cwmp:SetParameterValuesResponse>" << envelope_close();
  return out.str();
}

std::string build_reboot_response(const std::string& id) {
  return envelope_open(id) + "<cwmp:RebootResponse/>" + envelope_close();
}

std::string build_download_response(const std::string& id, int status, const std::string& start,
                                    const std::string& complete) {
  std::ostringstream out;
  out << envelope_open(id) << "<cwmp:DownloadResponse><Status>" << status << "</Status>"
      << "<StartTime>" << xml_escape(start) << "</StartTime><CompleteTime>" << xml_escape(complete)
      << "</CompleteTime></cwmp:DownloadResponse>" << envelope_close();
  return out.str();
}

std::string build_transfer_complete(const std::string& id, const TransferResult& result) {
  std::ostringstream out;
  out << envelope_open(id) << "<cwmp:TransferComplete><CommandKey>"
      << xml_escape(result.command_key) << "</CommandKey><FaultStruct><FaultCode>"
      << result.fault_code << "</FaultCode><FaultString>" << xml_escape(result.fault_string)
      << "</FaultString></FaultStruct><StartTime>" << xml_escape(result.start_time)
      << "</StartTime><CompleteTime>" << xml_escape(result.complete_time)
      << "</CompleteTime></cwmp:TransferComplete>" << envelope_close();
  return out.str();
}

std::string build_fault_response(const std::string& id, const std::string& method,
                                 int fault_code, const std::string& fault_string) {
  std::ostringstream out;
  out << envelope_open(id) << "<soap-env:Fault><faultcode>Client</faultcode><faultstring>CWMP fault</faultstring>"
      << "<detail><cwmp:Fault><FaultCode>" << fault_code << "</FaultCode><FaultString>"
      << xml_escape(fault_string) << "</FaultString><SetParameterValuesFault>"
      << "<ParameterName>" << xml_escape(method) << "</ParameterName><FaultCode>" << fault_code
      << "</FaultCode><FaultString>" << xml_escape(fault_string)
      << "</FaultString></SetParameterValuesFault></cwmp:Fault></detail></soap-env:Fault>"
      << envelope_close();
  return out.str();
}

std::optional<RpcRequest> parse_rpc_request(const std::string& xml) {
  if (trim(xml).empty()) return std::nullopt;
  xmlDocPtr doc = xmlReadMemory(xml.data(), static_cast<int>(xml.size()), "cwmp.xml", nullptr,
                                XML_PARSE_NOERROR | XML_PARSE_NOWARNING | XML_PARSE_NONET);
  if (!doc) return std::nullopt;
  xmlNodePtr root = xmlDocGetRootElement(doc);
  RpcRequest req;
  req.id = node_text(find_first_local(root, "ID"));
  if (req.id.empty()) req.id = "0";

  const char* methods[] = {"GetParameterValues", "SetParameterValues", "Reboot", "Download",
                           "ScheduleInform", "GetParameterNames"};
  xmlNodePtr method_node = nullptr;
  for (const char* method : methods) {
    method_node = find_first_local(root, method);
    if (method_node) {
      req.method = method;
      break;
    }
  }
  if (!method_node) {
    xmlFreeDoc(doc);
    return std::nullopt;
  }

  if (req.method == "GetParameterValues") {
    xmlNodePtr names = find_first_local(method_node, "ParameterNames");
    collect_local_text(names, "string", &req.parameter_names);
    for (auto& name : req.parameter_names) name = trim(name);
  } else if (req.method == "GetParameterNames") {
    req.parameter_path = trim(node_text(first_child_local(method_node, "ParameterPath")));
    req.next_level = bool_text(node_text(first_child_local(method_node, "NextLevel")));
  } else if (req.method == "SetParameterValues") {
    xmlNodePtr list = find_first_local(method_node, "ParameterList");
    for (xmlNodePtr cur = list ? list->children : nullptr; cur; cur = cur->next) {
      if (cur->type != XML_ELEMENT_NODE ||
          xmlStrcmp(cur->name, BAD_CAST "ParameterValueStruct") != 0) {
        continue;
      }
      std::string name = trim(node_text(first_child_local(cur, "Name")));
      std::string value = node_text(first_child_local(cur, "Value"));
      if (!name.empty()) req.parameter_values[name] = value;
    }
  } else if (req.method == "Reboot") {
    req.command_key = node_text(first_child_local(method_node, "CommandKey"));
  } else if (req.method == "Download") {
    req.command_key = node_text(first_child_local(method_node, "CommandKey"));
    req.file_type = node_text(first_child_local(method_node, "FileType"));
    req.url = node_text(first_child_local(method_node, "URL"));
    req.username = node_text(first_child_local(method_node, "Username"));
    req.password = node_text(first_child_local(method_node, "Password"));
    std::string delay = node_text(first_child_local(method_node, "DelaySeconds"));
    if (!delay.empty()) req.delay_seconds = std::stoi(delay);
  }

  xmlFreeDoc(doc);
  return req;
}

bool is_empty_response(const std::string& body) {
  std::string t = trim(body);
  if (t.empty()) return true;
  return t.find("<soap") == std::string::npos && t.find("Envelope") == std::string::npos;
}

}  // namespace travu
