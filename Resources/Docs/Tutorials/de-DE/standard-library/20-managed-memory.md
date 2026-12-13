# 20: Ein Binärpaket lesen und kopieren

Sie schreiben einen Vier-Byte-Wert, untersuchen ihn über eine schreibgeschützte Ansicht und bewahren einen unabhängigen Schnappschuss, während der ursprüngliche Puffer wächst. Installieren Sie die Runtime samt Standardbibliothek und wählen Sie VM oder Mixed; eigenständiges Quell-AOT unterstützt diese Funktion nicht.

## 1. Das Programm speichern

Speichern Sie Folgendes als `memory-packet.vs`. Reservieren Sie acht mit Nullen gefüllte Bytes. Schreiben Sie an Offset 1 in Big-Endian-Reihenfolge, sodass das erste Byte des Vier-Byte-Headers den Wert 1 hat.

```VeroScript
import "memory.vs";

int main()
{
	auto packet = new std::memory::buffer(8);
	std::memory::write<uint32>(packet, 1, 0x01020304u, std::memory::byte_order::big);
	auto header = packet.readonly_slice(1, 4);
	print(header.get(0));
	assert(std::memory::read<uint32>(header, 0, std::memory::byte_order::big) == 0x01020304u);
	auto snapshot = std::memory::clone(packet);
	packet.resize(16);
	print(snapshot.size());
	print(packet.size());
	return 0;
}
```

## 2. Prüfen und ausführen

```powershell
veroscript --backend=vm --check memory-packet.vs
veroscript --backend=vm memory-packet.vs
```

```text
1
8
16
```

Das Programm gibt 1, 8 und 16 aus. Die Ansicht teilt sich die Bytes des Pakets; der Klon besitzt eine eigene Kopie. Durch das Vergrößern des Pakets auf 16 läuft `header` ab, sodass das Programm nicht mehr daraus liest. Der Schnappschuss bleibt acht Bytes groß.

## 3. Selbst ausprobieren

Ändern Sie die Byte-Reihenfolge beim Lesen und Schreiben auf `little`; das erste Header-Byte wird 4. Ersetzen Sie `clone` durch eine einfache Zuweisung: Beide Namen teilen sich den Puffer, sodass beide Größen 16 werden. Erstellen Sie schließlich nach `resize` eine neue schreibgeschützte Ansicht und prüfen Sie deren Bytes. Verwenden Sie die abgelaufene Ansicht nicht erneut.

## 4. Die passende Operation wählen

Verwenden Sie eine Ansicht für temporären, begrenzten Zugriff, `clone` oder `to_array` für eine Kopie und `from_array` zum Wiederherstellen von Bytes. Speichern Sie keine nativen Adressen oder Objekt-IDs dauerhaft. Für hosteigene Puffer und Leases nutzen Sie den passenden SDK-Leitfaden.

[Referenz](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md)

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/standard-library/20-managed-memory.md) · [de-DE](20-managed-memory.md) · [es-ES](../../es-ES/standard-library/20-managed-memory.md) · [fr-FR](../../fr-FR/standard-library/20-managed-memory.md) · [it-IT](../../it-IT/standard-library/20-managed-memory.md) · [ja-JP](../../ja-JP/standard-library/20-managed-memory.md) · [ko-KR](../../ko-KR/standard-library/20-managed-memory.md) · [pt-BR](../../pt-BR/standard-library/20-managed-memory.md) · [ru-RU](../../ru-RU/standard-library/20-managed-memory.md) · [zh-CN](../../zh-CN/standard-library/20-managed-memory.md) · [zh-TW](../../zh-TW/standard-library/20-managed-memory.md)
