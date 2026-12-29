// Lines of text a phone still has to get: it was behind when they came. In order, and of each kind (the first word) only the newest, so it never grows. test/meters_test.cpp
#pragma once
template <class S, int N = 8> struct Owed {
  S line[N]; int n = 0;
  static bool same(const S& a, const S& b) { for (unsigned i = 0;; i++) { char x = i < a.length() ? a[i] : ' ', y = i < b.length() ? b[i] : ' '; if (x != y) return false; if (x == ' ') return true; } }
  void drop(int k) { for (n--; k < n; k++) line[k] = line[k + 1]; line[n] = S(); }
  void add(const S& s) { for (int k = 0; k < n; k++) if (same(line[k], s)) { drop(k); break; } if (n == N) drop(0); line[n++] = s; }
  void clear() { while (n) drop(n - 1); }
};
