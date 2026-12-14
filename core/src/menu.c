#include "demo.h"
#include <string.h>
/* 1 means a full line, 0 EOF, -1 invalid input, -2 I/O error. */
static int line(FILE *in, char *buf, size_t cap) {
  size_t n = 0;
  int c, bad = 0, pending_cr = 0;
  while ((c = fgetc(in)) != EOF && c != '\n') {
    if (pending_cr) {
      if (n + 1 >= cap)
        bad = 1;
      else if (!bad)
        buf[n++] = '\r';
      pending_cr = 0;
    }
    if (c == '\r')
      pending_cr = 1;
    else if (c == 0 || n + 1 >= cap)
      bad = 1;
    else if (!bad)
      buf[n++] = (char)c;
  }
  if (c == EOF)
    return ferror(in) ? -2 : 0;
  if (bad)
    return -1;
  buf[n] = '\0';
  return 1;
}
static int ask(FILE *in, FILE *out, const char *prompt, char *buf, size_t cap) {
  for (;;) {
    if (fprintf(out, "%s", prompt) < 0 || fflush(out) == EOF)
      return -2;
    int r = line(in, buf, cap);
    if (r != -1)
      return r;
    if (fprintf(out, "Entrada inválida ou longa demais.\n") < 0)
      return -2;
  }
}
int clab_menu(FILE *in, FILE *out, FILE *err, clab_process_fn process) {
  int first = 0;
  char choice[17], text[65], input[4096], output[4096];
  for (;;) {
    if (fprintf(out, "\n=== Compression Lab ===\n1 Comprimir arquivo\n2 "
                     "Descomprimir arquivo\n3 Inspecionar container HUF1\n4 "
                     "Verificar integridade\n5 Explorar Huffman\n6 Simulação "
                     "passo a passo\n7 Exemplos educacionais\n0 Sair\n") < 0)
      return first ? first : 5;
    int r = ask(in, out, "Opção: ", choice, sizeof choice);
    if (r <= 0)
      return r == -2 ? (first ? first : 5) : first;
    if (!strcmp(choice, "0"))
      return first;
    if (strlen(choice) != 1 || choice[0] < '1' || choice[0] > '7') {
      fprintf(out, "Opção inválida.\n");
      continue;
    }
    int option = choice[0] - '0', rc = 0;
    if (option <= 4) {
      r = ask(in, out, "Arquivo de entrada: ", input, sizeof input);
      if (r <= 0)
        return r == -2 ? (first ? first : 5) : first;
      if (!*input)
        continue;
      if (option <= 2) {
        r = ask(in, out, "Arquivo de saída: ", output, sizeof output);
        if (r <= 0)
          return r == -2 ? (first ? first : 5) : first;
        if (!*output)
          continue;
      }
      const char *names[] = {"compress", "decompress", "inspect", "verify"};
      rc = process(names[option - 1], input, option <= 2 ? output : NULL, out,
                   err);
    } else if (option <= 6) {
      r = ask(in, out, "Texto (até 64 bytes): ", text, sizeof text);
      if (r <= 0)
        return r == -2 ? (first ? first : 5) : first;
      rc = clab_demo((const uint8_t *)text, strlen(text), option == 6, 0, out,
                     in);
    } else {
      static const uint8_t *const examples[] = {
          (const uint8_t *)"ABRACADABRA",
          (const uint8_t *)"AAAAAAAAA",
          (const uint8_t *)"ABCD",
          (const uint8_t *)"ABC",
          (const uint8_t *)"AAB",
          (const uint8_t *)"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABCDE",
          (const uint8_t *)"",
          (const uint8_t *)"X",
          (const uint8_t *)"AB"};
      static const uint8_t binary[] = {0, 27, 65, 255, 0};
      fprintf(
          out,
          "1 ABRACADABRA\n2 Repetição\n3 Frequências iguais\n4 ABC\n5 AAB\n6 "
          "Assimetria\n7 Vazio\n8 Símbolo único\n9 Metadados\n10 Binário\n");
      r = ask(in, out, "Exemplo: ", choice, sizeof choice);
      if (r <= 0)
        return r == -2 ? (first ? first : 5) : first;
      if (!strcmp(choice, "10"))
        rc = clab_demo(binary, sizeof binary, 0, 0, out, in);
      else if (strlen(choice) == 1 && choice[0] >= '1' && choice[0] <= '9') {
        size_t i = (size_t)(choice[0] - '1');
        rc = clab_demo(examples[i], strlen((const char *)examples[i]), 0, 0,
                       out, in);
      } else {
        fprintf(out, "Opção inválida.\n");
        continue;
      }
    }
    if (rc == 6)
      return first;
    if (rc == 7)
      continue;
    if (rc && !first)
      first = rc;
    if (ferror(out) || ferror(err))
      return first ? first : 5;
    fprintf(out, "Resultado: %d\n", rc);
  }
}
