# 20: Leggere e copiare un pacchetto binario

In questo tutorial scriverai un valore a quattro byte, lo ispezionerai tramite una vista di sola lettura e conserverai uno snapshot indipendente mentre il buffer originale cresce. Installa il Runtime con la relativa libreria standard e scegli VM o Mixed; l'AOT sorgente autonomo non supporta questa funzionalità.

## 1. Salvare il programma

Salvare quanto segue come `memory-packet.vs`. Alloca otto byte azzerati e scrive all'offset 1 in ordine big-endian, così il primo byte dell'intestazione di quattro byte è 1.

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

## 2. Verificare ed eseguire

```powershell
veroscript --backend=vm --check memory-packet.vs
veroscript --backend=vm memory-packet.vs
```

```text
1
8
16
```

Il programma stampa 1, 8 e 16. La vista condivide i byte del pacchetto; il clone possiede una copia. Ridimensionare il pacchetto a 16 fa scadere `header`, quindi il programma non lo legge più. Lo snapshot resta di otto byte.

## 3. Provare in autonomia

Cambiare l'ordine dei byte in `little` sia in lettura sia in scrittura: il primo byte dell'intestazione diventa 4. Sostituire `clone` con una semplice assegnazione: entrambi i nomi condividono il buffer, quindi entrambe le dimensioni diventano 16. Infine, creare una nuova vista di sola lettura dopo il ridimensionamento e verificarne i byte. Non riutilizzare la vista scaduta.

## 4. Scegliere l'operazione corretta

Usare una vista per l'accesso temporaneo limitato, `clone` o `to_array` per una copia e `from_array` per ripristinare i byte. Non persistere indirizzi nativi o ID oggetto. Per buffer e lease posseduti dall'host, consultare la guida SDK corrispondente.

[Riferimento](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md)

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/standard-library/20-managed-memory.md) · [de-DE](../../de-DE/standard-library/20-managed-memory.md) · [es-ES](../../es-ES/standard-library/20-managed-memory.md) · [fr-FR](../../fr-FR/standard-library/20-managed-memory.md) · [it-IT](20-managed-memory.md) · [ja-JP](../../ja-JP/standard-library/20-managed-memory.md) · [ko-KR](../../ko-KR/standard-library/20-managed-memory.md) · [pt-BR](../../pt-BR/standard-library/20-managed-memory.md) · [ru-RU](../../ru-RU/standard-library/20-managed-memory.md) · [zh-CN](../../zh-CN/standard-library/20-managed-memory.md) · [zh-TW](../../zh-TW/standard-library/20-managed-memory.md)
