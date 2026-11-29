# USB Host no P4 — regra para hubs (FS/LS atrás de hub)

Data: 2026-11-29. Regra derivada de P8 de
`docs/esp32-p4-repos-analise.md`. Aplica-se a qualquer pack Node32-HUB com host
USB (P4 CNC, P4 USB Server, CAM P4/UVC) e a futuros packs com hub externo.

## 1. Regra

1. **Dispositivos full-speed (FS) ou low-speed (LS) têm de estar numa porta root
   do P4.** Atrás de um hub high-speed (HS) não funcionam na stack de host do
   ESP-IDF 5.5 que usamos.
2. **Câmara UVC FS atrás de hub é impossível por especificação**: o *transaction
   translator* (TT) do USB 2.0 só trata control/bulk/interrupt; isochronous não
   passa por *split transactions*. Câmara isoc tem de estar na root port (ou ser
   HS, caso em que não precisa de TT).
3. **HS atrás de hub HS funciona** (incluindo isoc HS), desde que o hub seja
   alimentado e o limite de portas da stack seja respeitado.
4. Se um pack P4 precisar mesmo de um hub com FS/LS: **avaliar TinyUSB host**
   (o driver DWC2 faz *split transactions*) em vez de forçar a stack do IDF.
   Mudar de stack é um item próprio, com regressão de todos os dispositivos.

## 2. Porque é que isto é verdade (IDF 5.5)

O core Arduino P4 (3.3.12) traz:

```
CONFIG_USB_HOST_HUBS_SUPPORTED=y
CONFIG_USB_HOST_HUB_MULTI_LEVEL=y
```

Ou seja, hubs externos **são** suportados — mas a documentação oficial do
ESP-IDF v5.5 para o USB Host lista, na secção *External Hubs*, os limites do
driver:

> The External Hub Driver: **No Transaction Translator layer (No FS/LS Devices
> support when a Hub is attached to HS Host)**.
>
> The External Hub Driver: Remote Wakeup feature is not supported (External Hubs
> are active, even if there are no devices inserted).
>
> The External Hub Driver: Doesn't handle error cases (overcurrent handling,
> errors during initialization etc. are not implemented yet).

Sem TT não há *split transactions*: um dispositivo FS/LS atrás de um hub HS não
chega a enumerar/transferir. O BMDS confirmou o mesmo comportamento na prática
noutra versão do IDF (hub enumera, o primeiro transfer do dispositivo LS falha)
e resolveu-o com TinyUSB, cujo driver de host DWC2 implementa splits.

Em USB 2.0 o TT existe precisamente para control/bulk/interrupt; **isochronous
não é dividido**, por isso nenhuma stack consegue pôr uma câmara isoc FS atrás de
um hub. O nosso próprio código já recusa esse caso
(`chatgpt/src/camera_p4_usb_isoc.h`: "full-speed isochronous device behind a hub:
USB 2.0 does not split isoc — plug it into a ROOT port").

## 3. O nosso hardware e software hoje

- As placas P4 usadas (P4-Module-DEV-KIT) expõem a porta OTG **directamente**
  (root port), sem hub. Não há hub em nenhum pack actual.
- `PACK_P4_CNC`: GRBL por USB Host na root port.
- `PACK_P4_USB_SERVER`: exporta dispositivos USB/IP da root port.
- `CAM_P4`: UVC na root port (o caminho isoc já assume root port).
- O hub FE1.1s existe na placa Olimex ESP32-P4-PC (4 portas), não na nossa; foi
  lá que o BMDS mediu o problema.

## 4. Se um pack P4 ganhar um hub

Antes de desenhar:

1. Confirmar a velocidade de cada dispositivo (descriptor/`lsusb`-like): FS/LS
   não pode ficar atrás do hub.
2. Câmara: isoc FS → root port obrigatória; isoc HS → hub HS ok.
3. Testar enumeração **e o primeiro transfer** de cada dispositivo atrás do hub;
   falha no primeiro transfer de um FS/LS é o limite do IDF, não avaria.
4. Se FS/LS atrás do hub for requisito: avaliar TinyUSB host (splits) num item
   separado, com regressão dos dispositivos actuais.

## 5. Referências

- ESP-IDF v5.5 — USB Host (External Hubs):
  <https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32p4/api-reference/peripherals/usb_host.html>
- USB 2.0 specification — transaction translator / split transactions
  (control, bulk e interrupt; isochronous não).
- BMDS `docs/HARDWARE.md` — "The USB-A ports need split transactions" (hub
  FE1.1s da Olimex; TinyUSB resolve).
- `docs/esp32-p4-repos-analise.md` §P8 e §2.3 (USB).
- `chatgpt/src/camera_p4_usb_isoc.h` — recusa isoc FS atrás de hub.
