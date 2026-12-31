#ifndef WEBSERVER_H
#define WEBSERVER_H

#include "Installer.h"

#define STORM_DISCOVERY_UDP_PORT 12814

// Set installer reference (call before Start)
void WebServer_SetInstaller(Installer* inst);

// Initialize and start HTTP servers (12813 STORM, 12800 RPI, 12801 PackageFlow) + UDP beacon (12814)
int WebServer_Start(int port = 12813, int rpiPort = 12800, int pkgFlowPort = 12801);

int WebServer_GetPrimaryPort();
int WebServer_GetRpiPort();
int WebServer_GetPkgFlowPort();
int WebServer_GetDiscoveryPort();
bool WebServer_IsPrimaryPortActive();
bool WebServer_IsRpiPortActive();
bool WebServer_IsPkgFlowPortActive();
bool WebServer_IsDiscoveryActive();

void WebServer_SetLocalIp(const char* ip);
void WebServer_SetDaemonMode(bool enabled);
bool WebServer_IsDaemonMode();
bool WebServer_ProbeLocalDaemon(int port);
void WebServer_SetDiagState(bool hasGraphics, int graphicsError, bool firstFlipDone, uint32_t frameCount, int splashRet);
bool WebServer_GetLastSender(char* ip, size_t len, int* port);
void WebServer_RequestStop();
void WebServer_Stop();
bool WebServer_WaitForDrain(int timeoutMs);
bool WebServer_IsRunning();
const char* WebServer_GetLastError();

// Non-blocking poll of HTTP listeners + UDP discovery beacon (fast <5ms!)
void WebServer_Process();

// Dedicated background install worker loop (processes queued /api/install & /install/jobs asynchronously)
void WebServer_ProcessInstallQueue();

void WebServer_SendSuccess(int clientSocket, const char* jsonBody);
void WebServer_SendError(int clientSocket, int errorCode, const char* message);

#endif // WEBSERVER_H
