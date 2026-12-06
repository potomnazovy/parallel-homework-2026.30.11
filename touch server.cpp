#define WIN32_LEAN_AND_MEAN

#include <winsock2.h>
#include <windows.h>
#include <mswsock.h>
#include <cstdio>

bool sendFile(SOCKET client, HANDLE file)
{
  LARGE_INTEGER size;
  if (!GetFileSizeEx(file, &size))
  {
    return false;
  }

  const char* data = reinterpret_cast< const char* >(&size.QuadPart);
  for (int sent = 0; sent < 8; )
  {
    int n = send(client, data + sent, 8 - sent, 0);
    if (n <= 0)
    {
      return false;
    }

    sent += n;
  }

  const long long block = 1024LL * 1024 * 1024;
  LARGE_INTEGER pos{};

  while (pos.QuadPart < size.QuadPart)
  {
    long long left = size.QuadPart - pos.QuadPart;
    DWORD part = static_cast< DWORD >(left < block ? left : block);

    if (!SetFilePointerEx(file, pos, nullptr, FILE_BEGIN))
    {
      return false;
    }

    if (!TransmitFile(client, file, part, 0, nullptr, nullptr, 0))
    {
      return false;
    }

    pos.QuadPart += part;
  }

  return true;
}

void serve(SOCKET client)
{
  char name[64]{};
  if (recv(client, name, 63, MSG_WAITALL) != 63)
  {
    return;
  }

  HANDLE file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, nullptr,
    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

  if (file == INVALID_HANDLE_VALUE)
  {
    std::fprintf(stderr, "Cannot open %s (code %lu)\n", name, GetLastError());
    return;
  }

  if (!sendFile(client, file))
  {
    std::puts("Transfer failed");
  }

  CloseHandle(file);
}

int main()
{
  WSADATA wsa{};
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
  {
    return 1;
  }

  SOCKET server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  sockaddr_in addr{};

  addr.sin_family = AF_INET;
  addr.sin_port = htons(12345);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  bool ready = server != INVALID_SOCKET &&
    bind(server, reinterpret_cast< sockaddr* >(&addr), sizeof(addr)) == 0 &&
    listen(server, SOMAXCONN) == 0;

  if (ready)
  {
    std::puts("Listening on 127.0.0.1:12345");
    for (;;)
    {
      SOCKET client = accept(server, nullptr, nullptr);
      if (client == INVALID_SOCKET)
      {
        break;
      }

      serve(client);
      closesocket(client);
    }
  }

  std::fprintf(stderr, "Server error: %d\n", WSAGetLastError());

  if (server != INVALID_SOCKET)
  {
    closesocket(server);
  }

  WSACleanup();

  return 1;
}
