# IED-01 — Relé digital de proteção 50/51 com ESP32

Projeto acadêmico de Sistemas Microcontrolados — UTFPR.

## Objetivo
Simular um relé de sobrecorrente com supervisão remota. A corrente é representada por um potenciômetro (0–300 A), sem medição elétrica real.

## Arquitetura
ESP32 (Wokwi) → Wi-Fi → MQTT → Node-RED → Dashboard 2.0 e SQLite.

## Ajustes
- 50: 200 A, instantânea na lógica simulada.
- 51: 120 A, tempo definido de 3 s.
- 86: retenção do trip; reset permitido abaixo de 120 A.
- 52: estado lógico do disjuntor; fechamento simulado junto ao reset.

## GPIOs
| GPIO | Função |
|---|---|
| 34 | ADC 12 bits, potenciômetro |
| 25/26/27 | LEDs normal/pickup/trip |
| 18 | Reset com pull-up interno |
| 21/22 | OLED I2C SDA/SCL |

## Execução
1. Abra o projeto ESP32 no Wokwi com sketch.ino, diagram.json e libraries.txt (copiar do projeto validado).
2. Instale Node.js e execute `npm install -g node-red` e `node-red`.
3. Instale `@flowfuse/node-red-dashboard` e `node-red-node-sqlite` pelo gerenciador de paleta.
4. Importe `fluxo_ied01_v2.json` e faça Deploy.
5. Abra http://localhost:1880/dashboard/ied01 e inicie a simulação.

Broker público: broker.emqx.io:1883. Tópicos: `utfpr/gvc/ied01/telemetria` e `utfpr/gvc/ied01/eventos`. Apenas dados fictícios; não usar em instalações reais. SQLite cria `ied01.sqlite` com tabelas medicoes e eventos. Horários SQL em UTC.

## Testes
A versão inicial foi validada pelo autor em simulação: sinalizações, trip 50/51, reset, MQTT, gráfico e consulta SQL. A interface v2 requer validação adicional. A captura em docs mostra a versão inicial funcional.

## Critérios contemplados
Entrada/saída (10%), ADC/I2C (10%), MQTT (10%), SQL (10%), Wokwi (10%), dashboard (5%), documentação (5%). Protótipo físico e vídeo não fazem parte do escopo. Pontuação depende da avaliação docente.

## Limitações
Projeto didático. Não há medição CA/RMS real, persistência do bloqueio após reinício, garantia de entrega MQTT ou separação de reset e fechamento. Tentativas de conexão podem atrasar o processamento. Não utilizar para proteção de equipamentos reais.
