// Pruebas de ContadorSeq en la PC, con una NVS falsa que sobrevive a los "reinicios".
// Ejecutar desde firmware/: pio test -e pruebas

#include <unity.h>

#include "ContadorSeq.h"

namespace {

/** Hace de NVS: guarda el ultimo seq en memoria y cuenta las escrituras. */
class AlmacenSeqFalso : public AlmacenSeq {
public:
    uint32_t cargarSeq() const override { return seqGuardado; }
    void guardarSeq(uint32_t seq) const override {
        seqGuardado = seq;
        ++escrituras;
    }

    mutable uint32_t seqGuardado = 0;
    mutable int escrituras = 0;
};

}  // namespace

void setUp() {}
void tearDown() {}

void test_una_caja_nueva_empieza_en_1() {
    AlmacenSeqFalso nvs;
    ContadorSeq contador(nvs);
    contador.restaurar();
    TEST_ASSERT_EQUAL_UINT32(0, contador.ultimo());
    TEST_ASSERT_EQUAL_UINT32(1, contador.tomar());
    TEST_ASSERT_EQUAL_UINT32(2, contador.tomar());
}

void test_cada_numero_usado_se_guarda() {
    AlmacenSeqFalso nvs;
    ContadorSeq contador(nvs);
    contador.restaurar();
    contador.tomar();
    contador.tomar();
    TEST_ASSERT_EQUAL_UINT32(2, nvs.seqGuardado);
    TEST_ASSERT_EQUAL_INT(2, nvs.escrituras);
}

void test_despues_de_un_reinicio_sigue_creciendo() {
    AlmacenSeqFalso nvs;
    {
        ContadorSeq antesDelReinicio(nvs);
        antesDelReinicio.restaurar();
        for (int mensaje = 0; mensaje < 5; ++mensaje) {
            antesDelReinicio.tomar();
        }
    }
    ContadorSeq despuesDelReinicio(nvs);
    despuesDelReinicio.restaurar();
    TEST_ASSERT_EQUAL_UINT32(5, despuesDelReinicio.ultimo());
    TEST_ASSERT_EQUAL_UINT32(6, despuesDelReinicio.tomar());
}

void test_mirar_el_siguiente_no_lo_usa() {
    // Un reporte que falla al publicarse no deja un hueco: el proximo reusa el numero.
    AlmacenSeqFalso nvs;
    ContadorSeq contador(nvs);
    contador.restaurar();
    TEST_ASSERT_EQUAL_UINT32(1, contador.siguiente());
    TEST_ASSERT_EQUAL_UINT32(1, contador.siguiente());
    TEST_ASSERT_EQUAL_INT(0, nvs.escrituras);
    TEST_ASSERT_EQUAL_UINT32(1, contador.tomar());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_una_caja_nueva_empieza_en_1);
    RUN_TEST(test_cada_numero_usado_se_guarda);
    RUN_TEST(test_despues_de_un_reinicio_sigue_creciendo);
    RUN_TEST(test_mirar_el_siguiente_no_lo_usa);
    return UNITY_END();
}
