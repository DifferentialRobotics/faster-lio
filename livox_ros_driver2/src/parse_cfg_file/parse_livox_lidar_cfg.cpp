//
// The MIT License (MIT)
//
// Copyright (c) 2022 Livox. All rights reserved.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include "parse_livox_lidar_cfg.h"
#include <cstdlib>
#include <iostream>
#include <string>

namespace livox_ros {

bool LivoxLidarConfigParser::Parse(std::vector<UserLivoxLidarConfig> &lidar_configs) {
  FILE* raw_file = std::fopen(path_.c_str(), "rb");
  if (!raw_file) {
    std::cout << "failed to open config file: " << path_ << std::endl;
    return false;
  }

  lidar_configs.clear();
  char read_buffer[kMaxBufferSize];
  rapidjson::FileReadStream config_file(raw_file, read_buffer, sizeof(read_buffer));
  rapidjson::Document doc;

  do {
    if (doc.ParseStream(config_file).HasParseError()) {
      std::cout << "failed to parse config jason" << std::endl;
      break;
    }
    if (!doc.HasMember("lidar_configs") ||
        !doc["lidar_configs"].IsArray() ||
        0 == doc["lidar_configs"].Size()) {
      std::cout << "there is no user-defined config" << std::endl;
      break;
    }
    if (!ParseUserConfigs(doc, lidar_configs)) {
      std::cout << "failed to parse basic configs" << std::endl;
      break;
    }
    return true;
  } while (false);

  std::fclose(raw_file);
  return false;
}

bool LivoxLidarConfigParser::ParseUserConfigs(const rapidjson::Document &doc,
                                              std::vector<UserLivoxLidarConfig> &user_configs) {
  const rapidjson::Value &lidar_configs = doc["lidar_configs"];
  for (auto &config : lidar_configs.GetArray()) {
    if (!config.HasMember("ip")) {
      continue;
    }
    UserLivoxLidarConfig user_config;

    // parse user configs
    // 兼容现网部署：config 中写 "${LIDAR_IP}" 时，用环境变量 LIDAR_IP 替换。
    // 上游驱动默认只接受固定的 IP 字符串，这里恢复 1.4.4 的本地行为。
    std::string ip_str = config["ip"].GetString();
    const char *lidar_ip_env = std::getenv("LIDAR_IP");
    if (lidar_ip_env != nullptr && lidar_ip_env[0] != '\0') {
      const std::string placeholder = "${LIDAR_IP}";
      size_t pos = 0;
      while ((pos = ip_str.find(placeholder, pos)) != std::string::npos) {
        ip_str.replace(pos, placeholder.size(), lidar_ip_env);
        pos += std::string(lidar_ip_env).size();
      }
    }
    if (ip_str.find("${LIDAR_IP}") != std::string::npos) {
      std::cerr << "[错误] 环境变量 LIDAR_IP 未设置，无法确定雷达 IP。"
                << "请在 ~/.zshrc 中添加 export LIDAR_IP=<雷达IP> 后重新启动。"
                << std::endl;
      return false;
    }
    user_config.handle = IpStringToNum(ip_str);
    if (!config.HasMember("pcl_data_type")) {
      user_config.pcl_data_type = -1;
    } else {
      user_config.pcl_data_type = static_cast<int8_t>(config["pcl_data_type"].GetInt());
    }
    if (!config.HasMember("pattern_mode")) {
      user_config.pattern_mode = -1;
    } else {
      user_config.pattern_mode = static_cast<int8_t>(config["pattern_mode"].GetInt());
    }
    if (!config.HasMember("blind_spot_set")) {
      user_config.blind_spot_set = -1;
    } else {
      user_config.blind_spot_set = static_cast<int8_t>(config["blind_spot_set"].GetInt());
    }
    if (!config.HasMember("dual_emit_en")) {
      user_config.dual_emit_en = -1;
    } else {
      user_config.dual_emit_en = static_cast<uint8_t>(config["dual_emit_en"].GetInt());
    }
    if (!config.HasMember("extrinsic_parameter")) {
      memset(&user_config.extrinsic_param, 0, sizeof(user_config.extrinsic_param));
    } else {
      auto &value = config["extrinsic_parameter"];
      if (!ParseExtrinsics(value, user_config.extrinsic_param)) {
        memset(&user_config.extrinsic_param, 0, sizeof(user_config.extrinsic_param));
        std::cout << "failed to parse extrinsic parameters, ip: "
                  << IpNumToString(user_config.handle) << std::endl;
      }
    }
    user_config.set_bits = 0;
    user_config.get_bits = 0;

    user_configs.push_back(user_config);
  }

  if (0 == user_configs.size()) {
    std::cout << "no valid base configs" << std::endl;
    return false;
  }
  std::cout << "successfully parse base config, counts: "
            << user_configs.size() << std::endl;
  return true;
}

bool LivoxLidarConfigParser::ParseExtrinsics(const rapidjson::Value &value,
                                             ExtParameter &param) {
  if (!value.HasMember("roll")) {
    param.roll = 0.0f;
  } else {
    param.roll = static_cast<float>(value["roll"].GetFloat());
  }
  if (!value.HasMember("pitch")) {
    param.pitch = 0.0f;
  } else {
    param.pitch = static_cast<float>(value["pitch"].GetFloat());
  }
  if (!value.HasMember("yaw")) {
    param.yaw = 0.0f;
  } else {
    param.yaw = static_cast<float>(value["yaw"].GetFloat());
  }
  if (!value.HasMember("x")) {
    param.x = 0;
  } else {
    param.x = static_cast<int32_t>(value["x"].GetInt());
  }
  if (!value.HasMember("y")) {
    param.y = 0;
  } else {
    param.y = static_cast<int32_t>(value["y"].GetInt());
  }
  if (!value.HasMember("z")) {
    param.z = 0;
  } else {
    param.z = static_cast<int32_t>(value["z"].GetInt());
  }

  return true;
}

} // namespace livox_ros
