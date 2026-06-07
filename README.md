# 🔗 QueueSync C

Sistema de geração de senhas de atendimento baseado no modelo **Cliente/Servidor** com comunicação via **Sockets TCP/IP** e **programação concorrente** (Threads + Mutex).

> Projeto Integrador — Programação de Software Básico em C (ARA0363)

---

## 📋 Descrição

O **QueueSync C** simula um gerenciador de filas automatizado para ambientes de atendimento (bancos, clínicas, etc.). O sistema é composto por:

- **Servidor Central** — Gerencia a geração sequencial de senhas (`A001`, `A002`, ...) usando Mutex para evitar duplicatas, e trata múltiplos clientes simultaneamente com Threads.
- **Cliente (Terminal)** — Interface CLI onde o operador solicita novas senhas com um simples ENTER.

---

## 🏗️ Arquitetura

```
  ┌──────────────────────────────────────┐
  │  Notebook A (Servidor)               │
  │  IP: 192.168.x.x                     │
  │                                      │
  │  ┌──────────────────────────────┐    │
  │  │  server.exe (porta 8080)     │    │
  │  │  ┌────────┐  ┌────────┐     │    │
  │  │  │Thread 1│  │Thread 2│ ... │    │
  │  │  └───┬────┘  └───┬────┘     │    │
  │  │      │    MUTEX   │          │    │
  │  │      └─────┬──────┘          │    │
  │  │        senha_atual++         │    │
  │  └──────────────────────────────┘    │
  │         ▲               ▲            │
  │         │               │            │
  │    client.exe           │            │
  │    127.0.0.1            │            │
  └─────────────────────────┼────────────┘
                            │ Wi-Fi
  ┌─────────────────────────┼────────────┐
  │  Notebook B (Cliente)   │            │
  │                         │            │
  │    client.exe ──────────┘            │
  │    192.168.x.x                       │
  └──────────────────────────────────────┘
```

---

## ⚙️ Pré-requisitos

- **Sistema Operacional:** Windows 10/11
- **Compilador:** GCC (MinGW)
- **Rede:** Ambos os notebooks na mesma rede Wi-Fi (para teste remoto)

> **Não é necessário instalar nenhuma biblioteca ou framework externo.** As bibliotecas de rede (`winsock2`) e threads (`windows.h`) já vêm incluídas no MinGW e no próprio Windows.

### Verificar se o GCC já está instalado

Abra o terminal (CMD ou PowerShell) e rode:
```bash
gcc --version
```
Se aparecer a versão (ex: `gcc.exe 15.2.0`), está pronto. Pule para a seção de **Compilação**.

### Instalar o GCC (caso não tenha)

**Opção 1 — Via WinGet (mais rápido):**
```bash
winget install BrechtSanders.WinLibs.POSIX.UCRT
```
Após instalar, feche e reabra o terminal.

**Opção 2 — Download manual:**
1. Acesse https://www.mingw-w64.org/
2. Baixe a versão mais recente
3. Extraia e adicione a pasta `mingw64\bin` ao **PATH** do Windows

---

## 🔨 Compilação

### Servidor
```bash
cd server
gcc server.c -o server.exe -lws2_32
```

### Cliente
```bash
cd client
gcc client.c -o client.exe -lws2_32
```

> **Nota:** A flag `-lws2_32` é necessária para linkar a biblioteca Winsock do Windows.

---

## 🚀 Execução

### 1. Iniciar o Servidor (Notebook A)
```bash
cd server
server.exe
```

O servidor irá exibir:
```
============================================
       QueueSync C - Servidor Central
============================================

[16:30:00] [SERVIDOR] Winsock inicializado com sucesso.
[16:30:00] [SERVIDOR] Mutex criado com sucesso.
[16:30:00] [SERVIDOR] Socket TCP criado.
[16:30:00] [SERVIDOR] Bind realizado na porta 8080.
[16:30:00] [SERVIDOR] Aguardando conexoes na porta 8080...
```

### 2. Iniciar o Cliente 1 — Mesmo Notebook (Notebook A)
```bash
cd client
client.exe 127.0.0.1
```

### 3. Iniciar o Cliente 2 — Notebook Remoto (Notebook B)

Primeiro, descubra o IP do Notebook A:
```bash
ipconfig
```
Procure o **Endereço IPv4** do Wi-Fi.

Depois, no Notebook B:
```bash
cd client
client.exe (ip do notebook A)
```

---

## 🎮 Uso

No terminal do cliente:
```
--------------------------------------------
  Pressione ENTER para gerar nova senha
  Digite 'Q' para sair
--------------------------------------------
>
```

- **ENTER** → Gera e exibe a próxima senha
- **Q** → Encerra a conexão

Exemplo de saída:
```
  +------------------------------+
  |    SENHA GERADA: A001        |
  +------------------------------+
```

---

## 🔒 Firewall

Na primeira execução do `server.exe`, o Windows pode solicitar permissão de rede. Clique em **"Permitir acesso"** (redes privadas).

Se necessário, libere manualmente (CMD como Administrador):
```bash
netsh advfirewall firewall add rule name="QueueSync Server" dir=in action=allow protocol=TCP localport=8080
```

---

## 🛠️ Tecnologias Utilizadas

| Tecnologia | Uso |
|---|---|
| **Linguagem C** | Desenvolvimento completo |
| **Winsock2** (`winsock2.h`) | Comunicação TCP/IP |
| **Windows API** (`windows.h`) | Threads (`CreateThread`) e Mutex (`CreateMutex`) |
| **GCC (MinGW)** | Compilação |

---

## 📚 Conceitos Aplicados

- **Sockets TCP/IP** — Comunicação confiável cliente/servidor
- **Programação Concorrente** — Múltiplas threads tratando clientes simultaneamente
- **Exclusão Mútua (Mutex)** — Prevenção de condição de corrida na geração de senhas
- **Tratamento de Erros** — Desconexões tratadas sem derrubar o servidor
