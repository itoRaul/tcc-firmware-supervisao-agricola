# Monitoramento de Bicudo-do-Algodoeiro com ESP32 (TCC)

Firmware em C++ (Arduino) para uma rede de monitoramento de armadilhas do bicudo-do-algodoeiro (*Anthonomus grandis*) utilizando placas **ESP32**, comunicação local sem fio via **ESP-NOW** e envio de telemetria por **HTTP** para uma API em **Laravel**.

> **Nota:** Nesta versão de testes, os valores de contagem de bicudos (`weevil_count`) e nível de bateria (`battery_level`) são simulados via `random()` para validar a comunicação ponta a ponta entre os nós sensores, o gateway e o backend.

---

## Arquitetura do Sistema

```text
┌──────────────────────────┐        ESP-NOW (Broadcast)        ┌──────────────────────────────┐        HTTP POST (JSON)        ┌─────────────────────┐
│   Nó Sensor Remoto       │ ────────────────────────────────▶ │   Gateway + Sensor Local     │ ─────────────────────────────▶ │     API Laravel     │
│ (sketch_aug13a_no_sensor)│                                   │   (sketch_aug11a_gateway)    │                                │  POST /api/readings │
└──────────────────────────┘                                   └──────────────────────────────┘                                └─────────────────────┘
```

1. **Nó Sensor Remoto (`sketch_aug13a_no_sensor`)**: lê seu endereço MAC físico, gera os dados de telemetria a cada 10 segundos e os transmite via **ESP-NOW** em modo broadcast (`FF:FF:FF:FF:FF:FF`), sem precisar se conectar diretamente ao Wi-Fi.
2. **Gateway e Sensor Local (`sketch_aug11a_gateway`)**: conecta-se à rede Wi-Fi, escuta pacotes ESP-NOW dos nós remotos, realiza também sua própria leitura local a cada 10 segundos e encaminha todos os pacotes via `HTTP POST` (JSON) para a API Laravel.

---

## Estrutura do Projeto

```text
.
├── .gitignore
├── README.md
├── sketch_aug11a_gateway/
│   ├── sketch_aug11a_gateway.ino   # Firmware do Gateway (ESP-NOW RX + leitura local + HTTP POST)
│   └── secrets.example.h           # Modelo de credenciais Wi-Fi e URL da API
└── sketch_aug13a_no_sensor/
    └── sketch_aug13a_no_sensor.ino # Firmware do Nó Sensor remoto (ESP-NOW TX)
```

---

## Formato dos Dados Enviados

Os dois firmwares compartilham a estrutura `struct_telemetry`, que o gateway converte para JSON antes de enviar à API:

```json
{
  "mac_address": "AA:BB:CC:DD:EE:FF",
  "weevil_count": 5,
  "battery_level": 97.40,
  "rssi": -58
}
```

| Campo | Tipo | Descrição |
| :--- | :--- | :--- |
| `mac_address` | `string` | Endereço MAC físico do ESP32 transmissor |
| `weevil_count` | `int` | Quantidade de bicudos detectados na leitura |
| `battery_level` | `float` | Nível de bateria em porcentagem (`%`) |
| `rssi` | `int` | Intensidade do sinal Wi-Fi (`dBm`) |

---

## Pré-requisitos

- **Arduino IDE** (ou PlatformIO) com o pacote **ESP32** instalado *(os callbacks de ESP-NOW são compatíveis com as versões 2.x e 3.x do core `arduino-esp32`)*.
- 1 ou mais placas **ESP32** (1 para o gateway e quantas desejar como nós sensores).
- API **Laravel** em execução na mesma rede local, expondo o endpoint `POST /api/readings`.

---

## Como Configurar e Executar

### 1. Configurar credenciais do Gateway

Copie o arquivo de exemplo `sketch_aug11a_gateway/secrets.example.h` para `sketch_aug11a_gateway/secrets.h`:

```bash
cp sketch_aug11a_gateway/secrets.example.h sketch_aug11a_gateway/secrets.h
```

Edite `sketch_aug11a_gateway/secrets.h` (este arquivo está no `.gitignore` e não será enviado ao GitHub) com os dados da sua rede:

```cpp
#pragma once

const char *WIFI_SSID = "SUA_REDE_WIFI";
const char *WIFI_PASSWORD = "SUA_SENHA_WIFI";
const char *API_URL = "http://192.168.X.Y:8000/api/readings";
```

> **Importante:** Em `API_URL`, informe o **IP local (IPv4)** da máquina onde o Laravel está rodando. Não use `localhost`, pois no ESP32 `localhost` aponta para a própria placa.

### 2. Iniciar a API Laravel na rede local

No servidor backend, inicie o Laravel escutando em todas as interfaces de rede e certifique-se de que a porta esteja liberada no firewall:

```bash
php artisan serve --host=0.0.0.0 --port=8000
```

### 3. Gravar o Gateway e verificar o canal Wi-Fi

1. Abra `sketch_aug11a_gateway/sketch_aug11a_gateway.ino` na Arduino IDE e faça o upload para o ESP32 Gateway.
2. Abra o **Monitor Serial** em `115200 baud`.
3. Após conectar ao Wi-Fi, anote o número exibido em `Wi-Fi Channel`.

> O LED interno (`GPIO 2`) pisca durante a tentativa de conexão, permanece aceso quando conectado e pisca rapidamente a cada envio HTTP bem-sucedido.

### 4. Ajustar o canal e gravar o Nó Sensor

1. Abra `sketch_aug13a_no_sensor/sketch_aug13a_no_sensor.ino`.
2. Ajuste `#define WIFI_CHANNEL` para o **mesmo canal Wi-Fi** exibido pelo gateway no passo anterior (padrão atual: `6`). O ESP-NOW exige que transmissor e receptor operem no mesmo canal.
3. Faça o upload para o ESP32 do nó sensor e acompanhe os envios pelo Monitor Serial (`115200 baud`).

