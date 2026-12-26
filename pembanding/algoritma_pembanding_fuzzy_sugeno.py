import math

# Fungsi keanggotaan fuzzy (Persamaan 4.1 sampai 4.3)
def bahu_kiri(x, a, b):
    if x <= a:
        return 1.0
    if x >= b:
        return 0.0
    return (b - x) / (b - a)


def bahu_kanan(x, a, b):
    if x <= a:
        return 0.0
    if x >= b:
        return 1.0
    return (x - a) / (b - a)


def segitiga(x, a, b, c):
    if x <= a or x >= c:
        return 0.0
    if x <= b:
        return (x - a) / (b - a)
    return (c - x) / (c - b)


# 18 aturan pada Tabel 4.2: (suhu, kelembaban, cahaya, z)
# D=Dingin N=Nyaman P=Panas, K=Kering I=Ideal L=Lembab, R=Redup T=Terang
ATURAN = [
    ("N", "I", "R", 90), ("N", "I", "T", 70), ("N", "K", "R", 72),
    ("N", "K", "T", 55), ("N", "L", "R", 65), ("N", "L", "T", 45),
    ("P", "I", "R", 62), ("P", "I", "T", 42), ("P", "K", "R", 50),
    ("P", "K", "T", 30), ("P", "L", "R", 35), ("P", "L", "T", 15),
    ("D", "I", "R", 68), ("D", "I", "T", 50), ("D", "K", "R", 55),
    ("D", "K", "T", 38), ("D", "L", "R", 48), ("D", "L", "T", 25),
]


def fuzzifikasi(T, H, L):          # parameter himpunan pada Tabel 4.1
    suhu = {"D": bahu_kiri(T, 15, 20),
            "N": segitiga(T, 17, 20, 24),
            "P": bahu_kanan(T, 21, 35)}
    lembab = {"K": bahu_kiri(H, 20, 50),
              "I": segitiga(H, 40, 50, 65),
              "L": bahu_kanan(H, 55, 90)}
    cahaya = {"R": bahu_kiri(L, 0, 15),
              "T": bahu_kanan(L, 8, 100)}
    return suhu, lembab, cahaya


def hitung_ikt(T, H, L):
    suhu, lembab, cahaya = fuzzifikasi(T, H, L)
    jumlah_wz = 0.0
    jumlah_w = 0.0
    for s, h, c, z in ATURAN:
        w = suhu[s] * lembab[h] * cahaya[c]      # Persamaan (4.4)
        jumlah_wz += w * z
        jumlah_w += w
    if jumlah_w == 0:
        return 0.0
    return jumlah_wz / jumlah_w                  # Persamaan (4.5)


def kategori(ikt):
    if ikt <= 40:
        return "Tidak Nyaman"
    if ikt <= 70:
        return "Cukup Nyaman"
    return "Nyaman"


# Data uji: (suhu, kelembaban, cahaya, IKT sistem)
DATA = [
    (24.4, 58.7, 8.33, 56.41), (24.4, 58.0, 8.33, 57.65),
    (24.5, 58.0, 8.33, 57.65), (24.5, 58.0, 8.33, 57.65),
    (24.4, 58.2, 8.33, 57.31), (24.4, 58.2, 8.33, 57.31),
    (24.5, 58.1, 8.33, 57.48), (24.5, 58.1, 8.33, 57.48),
    (24.5, 58.2, 8.33, 57.31), (24.5, 58.2, 8.33, 57.31),
    (24.5, 58.6, 8.33, 56.59), (24.4, 59.0, 8.33, 55.84),
    (24.4, 59.0, 8.33, 55.84), (24.5, 59.4, 8.33, 55.04),
    (24.5, 59.4, 8.33, 55.04), (24.5, 58.5, 1.67, 56.94),
    (30.8, 74.9, 9.20, 34.37), (30.2, 75.9, 5.00, 35.00),
]


def uji_akurasi():
    selisih, galat, cocok = [], [], 0
    for T, H, L, sistem in DATA:
        ref = round(hitung_ikt(T, H, L) + 1e-9, 2)
        d = abs(sistem - ref)
        selisih.append(d)
        galat.append(d / ref * 100)
        if kategori(sistem) == kategori(ref):
            cocok += 1
    n = len(DATA)
    mae = sum(selisih) / n
    rmse = math.sqrt(sum(d * d for d in selisih) / n)
    mape = sum(galat) / n
    print("Selisih maksimum :", round(max(selisih), 2))
    print("MAE              :", round(mae, 4))
    print("RMSE             :", round(rmse, 4))
    print("MAPE             :", round(mape, 4), "%")
    print("Akurasi nilai    :", round(100 - mape, 3), "%")
    print("Akurasi kategori :", cocok, "dari", n)


def uji_aturan():
    pusat_T = {"D": 15, "N": 20, "P": 35}
    pusat_H = {"K": 20, "I": 50, "L": 90}
    pusat_L = {"R": 0, "T": 100}
    benar = 0
    for i, (s, h, c, z) in enumerate(ATURAN, 1):
        ikt = hitung_ikt(pusat_T[s], pusat_H[h], pusat_L[c])
        sesuai = abs(ikt - z) < 1e-9
        benar += sesuai
        print("Aturan", i, "IKT =", round(ikt, 2), "z =", z, sesuai)
    print("Aturan tervalidasi:", benar, "dari", len(ATURAN))


uji_akurasi()
uji_aturan()
