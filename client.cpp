#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <cstdio>
#include <cstring>

bool download(SOCKET server, const char* source, HANDLE out)
{
  char name[64]{};
  std::memcpy(name, source, std::strlen(source));

  for (int sent = 0; sent < 63; )
  {
    int n = send(server, name + sent, 63 - sent, 0);
    if (n <= 0)
    {
      return false;
    }

    sent += n;
  }

  long long left;
  if (recv(server, reinterpret_cast< char* >(&left), 8, MSG_WAITALL) != 8 || left < 0)
  {
    return false;
  }

  char buffer[8192];
  while (left > 0)
  {
    int count = left < 8192 ? static_cast< int >(left) : 8192;
    int n = recv(server, buffer, count, 0);

    if (n <= 0)
    {
      break;
    }

    DWORD written;
    if (!WriteFile(out, buffer, n, &written, nullptr) || written != static_cast< DWORD >(n))
    {
      break;
    }

    left -= n;
  }

  return left == 0;
}

int main(int argc, char* argv[])
{
  if (argc != 3 || std::strlen(argv[1]) > 63)
  {
    std::puts("Usage: client <source (max 63 bytes)> <new copy>");
    return 1;
  }

  WSADATA wsa{};
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
  {
    return 1;
  }

  HANDLE out = CreateFileA(argv[2], GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (out == INVALID_HANDLE_VALUE)
  {
    std::fprintf(stderr, "Cannot create %s (code %lu)\n", argv[2], GetLastError());
    WSACleanup();

    return 1;
  }

  SOCKET server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  sockaddr_in addr{};

  addr.sin_family = AF_INET;
  addr.sin_port = htons(12345);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  bool ok = server != INVALID_SOCKET && connect(server, reinterpret_cast< sockaddr* >(&addr), sizeof(addr)) == 0 &&
    download(server, argv[1], out);

  if (server != INVALID_SOCKET)
  {
    closesocket(server);
  }

  WSACleanup();
  ok = CloseHandle(out) && ok;

  if (!ok)
  {
    DeleteFileA(argv[2]);
  }

  std::puts(ok ? "File saved" : "Download failed");

  return ok ? 0 : 1;
}
