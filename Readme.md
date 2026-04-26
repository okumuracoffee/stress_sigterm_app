# Stress SIGTERM App (Linux Thread Shutdown Lab)

## 概要

本プロジェクトは、Linuxにおけるマルチスレッドアプリケーションの**安全な終了設計**を検証するための実験用コードです。

特に以下を目的としています。

- SIGTERM受信時の安全なスレッド停止
- ブロッキングI/O（epoll / poll / select / read / futex / condition_variable）の解除方法
- eventfd / pipe を用いた wakeup 設計
- スレッド join の安全性確認
- ログシステム（spdlog async）の安定終了

---

## 設計思想

このシステムは以下の2つの停止レイヤで構成されています。

---

### 1. 論理停止（stop_flag）

```cpp
std::atomic<bool> stop_flag;
````

* 全スレッドがループ終了条件として参照する
* SIGTERM受信後に `true` に設定される

---

### 2. カーネル停止解除（wakeup）

```cpp
eventfd_write(event_fd, 1);
```

および

```text
pipe write / condition_variable notify / futex wake
```

* ブロッキング中のスレッドを強制的に復帰させる
* poll / epoll / select / read を解除する

---

## システム構成

本アプリは複数のワーカースレッドで構成されます。

---

### CPU系

* cpu_worker（busy loop）

---

### I/O系

* io_worker（poll + eventfd）
* epoll_worker（epoll + eventfd）
* epoll_multi_worker（複数fd + shutdown統合）
* select_worker（select + pipe）
* read_worker（blocking read + pipe）
* write_worker（pipeバッファ制御）

---

### 同期系

* cv_worker（condition_variable）
* futex_worker（Linux futex）

---

### 負荷系

* log_spam_worker（ログ飽和テスト）
* sleep_worker（sleepループ）

---

## シャットダウン設計

### 1. SIGTERM受信

```cpp
sigwait(SIGTERM);
```

---

### 2. 停止フラグ通知

```cpp
stop_flag.store(true);
```

---

### 3. 全I/O待機解除

```cpp
eventfd_write(event_fd, 1);
g_cv.notify_all();
syscall(SYS_futex, ...);
```

---

### 4. スレッド join

```cpp
for (auto& th : worker_threads)
    th.join();
```

---

## eventfd の役割

eventfdは全体停止用の「ブロードキャスト通知」です。

### wakeup対象

* epoll_wait
* poll(-1)
* eventfd監視スレッド

### 特徴

* カーネルレベルのカウンタ通知
* epollと非常に相性が良い
* shutdown設計の定番

---

## pipe の役割

pipeはスレッド間のデータ駆動通知です。

### wakeup対象

* read_worker
* select_worker
* epoll監視対象

### 特徴

* 1byteでもreadを起こせる
* バッファ満杯でブロッキング可能
* ローカル通信向け

---

## epoll_multi_worker

複数FD + shutdown統合の典型例です。

### 監視対象

* pipe1（データA）
* pipe2（データB）
* event_fd（shutdown）

### イベント構造

```
epoll_wait
 ├─ pipe1 event
 ├─ pipe2 event
 └─ event_fd shutdown
```

---

## 安全終了シーケンス

```
SIGTERM
  ↓
signal_thread
  ↓
stop_flag = true
  ↓
eventfd_write / notify_all / futex wake
  ↓
各workerがブロッキング解除
  ↓
ループ終了
  ↓
join
  ↓
fd close
  ↓
logger shutdown
```

---

## 学習目的

本プロジェクトは以下の理解を目的としています。

* Linux I/O multiplexing（epoll / poll / select）
* ブロッキングI/Oの安全な解除方法
* マルチスレッド終了設計
* eventfd / pipe の使い分け
* shutdown design pattern

---

## 重要な設計ポイント

* stop_flag だけではスレッドは停止しない
* 必ず wakeup FD（eventfd / pipe）が必要
* join前にすべてのブロッキングを解除する必要がある
* shutdownは「論理停止 + カーネル解除」の二段構造

---

## ビルド

```bash
mkdir build
cd build
cmake ..
make -j
```

---

## 実行

```bash
./app
```

別端末から：

```bash
kill -TERM <pid>
```

---

## 補足

このコードは実運用アプリではなく、

**Linuxにおける安全なスレッド停止設計の教材**

として設計されています。



