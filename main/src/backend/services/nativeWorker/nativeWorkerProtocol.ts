export enum NativeWorkerMessageId {
  INIT = 1,
  SHUTDOWN = 2,
  MOUSE_TRAIL_UPDATE_CONFIG = 3,
  DESKTOP_BOARD_UPDATE_CONFIG = 4,
}

export enum NativeWorkerHostMessageId {
  HELLO = 0x80000001,
}